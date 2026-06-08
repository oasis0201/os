# 离散化 Unix V6++

> 要实现离散化的存储管理系统，最主要的是修改内存的分配和回收逻辑。
>
> 这里的内存分配和回收与程序内部的内存分配和回收不同，这里更强调以物理页框为单位的物理空间的管理。
>
> 从操作系统的角度来看，操作系统管理的是进程层面上的资源分配和回收。采用页式存储管理系统之后，操作系统以物理页框为单位给进程分配内存；然后由进程为程序执行时的内部数据结构进一步分配以字节为单位的内存。
>
> 理解了这一点我们就能进行后续的开发。

## Step 1. 添加位示图

在 `PageManager` 类中，实现了连续的物理内存分配和回收机制。在该类中，使用空闲分区表 `MapNode map[]` 来管理物理内存。因此，离散化的第一步就是将空闲分区表替换为位示图。

由于现有 Unix V6++ 并未启用内核堆，所以这里并不能动态申请内存。而是需要提前分配好空间作为位示图使用。从 `oos/targets/UnixV6++/bochsrc.bxrc` 中可以看到，虚拟机模拟的物理内存只有 `32M`。因此，这里选择申请 `0x400` 字节作为位示图使用。

> 之所以需要动态申请，是因为 `KernelPageManager` 和 `UserPageManager` 两个类都是继承自 `PageManager`，因此二者都会继承 `bitmap` 这个数据成员。但是内核区大小一般是远小于用户区的，所以使用相同长度的 `bitmap` 显然是不合理的。

在 `oos/src/include/Bitmap.h` 头文件中，定义了 `struct Bitmap` 如下：

```cpp
// Bitmap 管理的最大物理页框数
#define BITMAP_MAX_SIZE 0x2000

/**
 * @brief   位示图，用于管理物理页框
 * @details 位图占 0x400 字节，可管理 0x2000 个页框
 *          位图中每一位表示一个页框的使用情况，0 表示未使用，1 表示已使用
 */
struct Bitmap {
  unsigned char m_bitmap[BITMAP_MAX_SIZE / 8]; // 位示图
  unsigned long m_size;                        // 位示图实际管理的物理页框数
};
```

接着，需要修改 `class PageManager` 中的物理内存管理机制，改用页式存储管理对应的内存分配和回收算法。

这里由于 `SwapperManager` 和 `KernelAllocator` 类都使用到了 `Allocator` 类实现的连续内存管理算法，因此没有修改 `Allocator` 类，而是直接修改了 `PageManager` 中的 `AllocMemory` 和 `FreeMemory` 函数。

修改后的 `PageManager` **不再依赖** `Allocator` 类实现的内存分配算法来管理页面。

这一步主要涉及到三个文件：`src/include/Bitmap.h`、`src/include/PageManager.h` 和 `src/mm/PageManager.cpp`。

## Step 2. 修改二级页表机制

> `Unix V6++` 系统使用了二级页表来实现虚实地址映射，以完成程序对物理内存的访问。

在程序内部，直接使用的地址都是虚地址（即程序员在用户态看到的地址），这个地址最终会转化为物理地址从而进行访存。而这个转化过程就是使用的二级页表。

在连续的存储管理机制中，我们只需要知道正文段和可交换部分的起始地址和大小，就可以修改 0# 和 1# 用户页表以实现正确的虚实地址映射逻辑。

而在离散的存储管理机制中，由于正文段和可交换部分的物理存储不一定是连续的，因此不能只通过起始地址和大小就正确修改用户页表（当然起始地址的概念在离散化之后也不存在）。

所以，既然我们都要一个一个填写用户页表了，那么我们为什么还需要留下相对虚实地址映射表？

综上，修改二级页表机制的 **第一步** 是：*去除相对虚实地址映射表*。

去除相对虚实地址映射表之后，我们需要如何完善二级页表机制？最简单的是延续上学期的思想，但是我们也可以进行一些简化。

在原先的系统中，不同的进程在二级页表上，只有用户页表以及核心页表的最后一个 PTE（指向 PPDA 区）有差异（实际上 0# 用户页表没有差异）。

在切换现运行进程时（执行 `Swtch()` 函数），系统需要修改二级页表以建立新上台进程的虚实地址映射关系。在原先的系统中，核心页表的最后一个 PTE 由 `SwtchUStruct` 宏修改，用户页表由 `MemoryDescriptor::MapToPageTable()` 函数修改。

与连续存储方式中可能存在的，堆栈扩展导致进程图像物理地址大幅度改变不同。**离散存储方式并不会因为扩展而导致进程图像的整体迁移**。原因在于，离散存储方式只需要在扩展时申请或释放对应页框，而不需要完全申请一个新的内存空间去存放所有进程图像。所以在不考虑堆栈扩展的情况下，进程在创建之后，用户页表就已经是固定的了！

那么，为了简化切换现运行进程的逻辑，我们可以存储不同进程的用户页表，在进程切换时将页目录中指向用户页表的 PDE 的 BaseAddr 改为新上台进程的用户页表页框号即可。

顺着这个思路进一步简化，我们知道，虚空间中，用户空间虽然占 0x0 ~ 0x800000 这 8M 内存。但是一般情况下，代码段的起始地址都在 0x400000 之后。所以 0# 用户页表是可以为进程之间共享的。

综上，实际上只有 1# 用户页表是不同进程完全不同的了。所以我们的实现中，将 1# 用户页表为进程私有。在切换现运行进程时，只需修改页目录的 1# PDE 的 BaseAddress 指向为新运行进程的 1# 用户页表即可完成二级页表的切换。

但是此时会有 *一个问题* 出现，原先的系统中，在 `Swtch()` 函数中还调用了 `MapToPageTable()` 函数，重写了用户页表，如果我们因为 1# 用户页表在建立之后就基本不变，而删除了这里的重写逻辑。就会导致新进程在刚刚 fork 出来之后，并没有建立 1# 用户页表的映射。

这会出现致命错误：子进程在 fork 返回时，没有建立用户空间的虚实映射关系。这必然会导致访存错误。

所以，我们需要在 `NewProc()` 函数中添加一个建立 1# 用户页表映射逻辑的过程。

---

整理一下，在离散存储管理方式中，二级页表机制修改为：每个进程私有一张 1# 用户页表，删除相对虚实地址映射表，在切换现运行进程时，将页目录的 1# PDE 的 BaseAddress 修改为新上台进程的 1# 用户页表的物理页框号。同时在创建新进程时，就建立好用户空间的虚实映射关系。下面简单讨论编程实现。

1. 进程私有 1# 用户页表：

```cpp
PageTable* m_UserPageTableArray1; // 指向真正的 1# 用户页表线性地址
```

在 `MemoryDescriptor` 类中，删除相对虚实地址映射表指针，添加 1# 用户页表指针。并将 `Initialize()` 和 `Release()` 修改为对 1# 用户页表的物理内存的申请和释放。

删除 `MemoryDescriptor` 类中的建立相对虚实地址映射表功能，保留 `MapToPageTable()` 函数，并将该函数的功能改为：**建立 1# 用户页表的虚实映射关系**。

2. 切换进程时修改页目录指向：

```cpp
// src/proc/ProcessManager.cpp: Swtch() 172 ~ 175
PageDirectory& pd = Machine::Instance().GetPageDirectory();
pd.m_Entrys[1].m_PageTableBaseAddress =
  ((unsigned long)newu.u_MemoryDescriptor.m_UserPageTableArray1 - Machine::KERNEL_SPACE_START_ADDRESS) / PageManager::PAGE_SIZE;
FlushPageDirectory();
```

3. 在创建新进程时建立好用户空间的虚实映射：

```cpp
// src/proc/ProcessManager.cpp: NewProc() 116 ~ 118
Utility::MemCopy((unsigned long)pgTable,
  (unsigned long)u.u_MemoryDescriptor.m_UserPageTableArray1,
  PageManager::PAGE_SIZE);
```

## Step 3. 全面离散化

在做完上面这两步之后，全面离散化所依赖的所有机制基本都建立完成。下面就需要对从系统初始化到用户程序成功运行的整个过程进行跟踪，从而实现全面的离散化。

`Unix V6++` 系统的初始化过程如下：

1. 调用 `ProcessManager::SetupProcessZero` 手动创建 0# 进程
2. 0# 进程调用 `ProcessManager::NewProc()` 创建 1# 进程
3. 0# 进程执行 `Sched()` 函数，成为永远运行在核心态的唯一进程
4. 1# 进程返回用户态，调用 `exec` 系统调用执行 `shell.exe` 程序
5. 用户在命令行中输入命令，由 1# 进程执行的 shell 程序解析命令，如果需要创建新进程则执行 `fork` 系统调用
6. 1# 进程执行完 `fork` 系统调用后，执行 `wait` 系统调用等待子进程运行完毕
7. 执行完 `Swtch()` 函数之后，子进程从 `fork` 系统调用返回，然后执行 `exec` 系统调用运行应用程序
8. 子进程运行完程序之后，通过 `exit` 系统调用结束，在 `Process::Exit()` **中释放进程占用的资源**
9. 1# 进程被唤醒继续执行 `wait` 系统调用进一步回收子进程
10. 最后，1# 进程从 `wait` 系统调用返回，重复上述过程

> 上面这个过程并没有考虑子进程继续 `fork`

### Step 3.1. SetupProcessZero

在创建 0# 进程时，我们需要为新加的数据成员进行初始化。

<img src="./img/SetupProcessZero.png" width=500/>

值得指出的是，由于 0xc0203000 处的 1# 用户页表留给了 0# 进程，所以这里增加了对其的赋值。

此外，可以看到，`Process` 结构中添加了一个数据成员 `p_pageFrameAddr`，这个数据成员存储的是进程可交换部分占用的物理页框首地址，该数据成员沿用了连续存储管理方式中的物理图像组织方式，即：PPDA、数据段、栈。

这也是为什么需要为 `p_pageFrameAddr[0]` 赋予 `PROCESS_ZERO_PPDA_ADDRESS` 这一值。

### Step 3.2. NewProc

`NewProc` 函数主要完成的功能为：为进程初始化 1# 用户页表（包括分配内存）、分配 PPDA 区内存并初始化（在 COW 中还添加了增加引用计数的逻辑）。

这里需要指出的是最后添加的用户页表初始化过程（116 ~ 118）。

为什么需要在 `NewProc` 函数中添加这一逻辑？其根本在于 `Swtch` 函数逻辑的修改，在 `Swtch` 函数中，我们将对用户页表的修改改为了仅对页目录进行修改。这就造成了进程在实际运行前并没有真正建立用户页表的虚实映射逻辑。而子进程在上台运行时会先从 `fork` 系统调用返回，并将 `fork` 系统调用的返回值存入一个用户态变量中，这导致了虽然我们在 `Exec` 函数中加入了用户页表的虚实映射建立逻辑，但是进程会在真正执行到 `Exec` 函数之前就访问到用户空间，进而使得进程在 `fork` -> `exec` 的过程中产生 PageFault 异常。

### Step 3.3. Swtch

沿着系统的初始化过程，在 0# 进程创建完毕，并 fork 出 1# 进程之后，其就会执行 `Sched` 函数，在修改后的系统中，由于弃用了盘交换区，因此 0# 进程执行 `Sched` 函数大部分时间会在 Sleep 中。

实际的执行情况是，0# 进程执行 `Sched` 函数后，检测不到需要交换的进程，进而执行 `Sleep` 函数入睡。然后系统执行 `Swtch` 函数切换现运行进程，1# 进程上台。

下面介绍 `Swtch` 函数中的修改。

<img src="./img/Sched.png" width=800 />

在 `Swtch` 函数中，我们删去了用户页表映射逻辑，将其改为对页目录 1# PDE BaseAddress 的修改。这是因为在离散化存储系统中，不同进程之间共享除 1# 用户页表之外的所有二级页表。而不同进程之间在共享页表上只有页目录的 1# PDE，和核心页表的最后一个 PTE 不同，所以切换现运行进程之后需要将页目录的 1# PDE 和核心页表的最后一个 PTE 的指向修改正确。

这里核心页表的修改已经通过 `SwtchUStruct` 宏完成，因此只需要修改页目录的 1# PDE 即可。

> 为什么可以直接删除用户页表映射逻辑？
>
> 在离散化存储系统中，用户页表在初始化之后一般是不变的（除进程图像扩展之外 - 堆栈自动扩展），由于进程私有了一张用户页表，所以我们只需要在进程图像扩展时相应修改这张用户页表，而不需要每次都重新进行用户页表的映射。这样做可以简化进程切换时的逻辑，加快进程切换速度。

### Step 3.4. Exec

`Exec` 函数的主要功能是释放原运行程序占用的空间，并为新运行的程序分配空间，同时还需要为新运行程序构造运行所需的栈结构等。

在正式进入 `Exec` 函数修改的介绍之前，需要先解决 `PEParser::HeaderLoad` 函数中的一个小问题。

<img src="./img/HeaderLoad.png" width=900 />

原来的实现中 `sectionHeader` 是使用 `KernelPageManager` 在核心页表区申请了连续的 `0x2000` 字节空间。但是由于离散化之后，不能保证申请到的空间是连续的两个页框，而 `sectionHeader` 这一数据结构又是一个数组，所以这里在核心页表区预先分配两个页框给该结构。

<img src="./img/KernelPageManager.png" width=700 />

这一修改在 `KernelPageManager` 中亦有体现。

---

下面正式进入 `Exec` 的修改。

<img src="./img/Exec1.png" width=600/>

第一处修改不做过多解释，看注释即可。

```cpp
// oos/src/proc/ProcessManager.cpp: Exec() 564 ~ 577
/* 释放原进程图像的共享正文段，数据段，堆栈段 */
if (u.u_procp->p_textp != NULL) {
    u.u_procp->p_textp->XFree();
    u.u_procp->p_textp = NULL;
}
if (u.u_procp->p_size > PageManager::PAGE_SIZE) {
    // userPgMgr.FreeMemory(u.u_procp->p_size - PageManager::PAGE_SIZE, &u.u_procp->p_pageFrameAddr[1]);
    for (unsigned long i = 1; i < 0x400; ++i) {
        if (0 == userPgMgr.decrementReferenceCount(u.u_procp->p_pageFrameAddr[i])) {
            userPgMgr.FreeMemory(PageManager::PAGE_SIZE, u.u_procp->p_pageFrameAddr + i);
        }
    }
    u.u_procp->p_size = PageManager::PAGE_SIZE;
}
```

第二处修改值得具体说明。可以看到，这里选择不调用 `Expand` 函数，而是直接释放进程除 `PPDA` 之外的可交换部分占用的空间。这个操作的合理性在于，进程就算执行了 `exec` 系统调用以运行新的用户程序，其 `PPDA` 区应该是不变的，所以并不需要全部释放之前的进程图像。

这一操作同样可以使得在 `NewProc` 函数中对 `Process` 结构的 `p_addr` 数据成员的唯一一次赋值不会出现问题。因为 `PPDA` 的位置在进程的整个生命周期中永远不会改变。

<img src="./img/Exec3.png" width=650 />

第三处除了修改了函数调用之外，还删除了 `x_daddr` 这一 `Text` 结构的数据成员，原因在于弃用了盘交换区。

<img src="./img/Exec4.png" width=800 />

第四处将 `EstablishUserPageTable` 删除了，原因在于离散化之后并不存在相对地址映射表，更遑论建立相对地址映射表。

这里添加了 1# 用户页表的初始化逻辑，与 `NewProc` 不同的是，这里并不是使用父进程的 1# 用户页表进行初始化，而是使用位于 `0xc0203000` 处的保留 1# 用户页表进行初始化。原因在于 `NewProc` 函数是被 `fork` 系统调用所调用的，其完成的是从父进程拷贝出一份大致相同的子进程的任务。而 `exec` 系统调用则是抛开父进程，让子进程运行一个新的用户程序。

二者功能的不同导致这里初始化参考的对象也有所不同。

其次，由于弃用了盘交换区，这里删去了正文段在盘交换区上留副本的代码。

---

在继续前，插入对 `PEParser::Relocate` 的修改的介绍。

`PEParser::Relocate` 函数完成的是将磁盘上的用户程序加载到内存中的任务。

<img src="./img/Relocate.png" width=800/>

主要的修改就是删去了 `sectionHeader` 占用空间的释放，因为我们的系统中为 `sectionHeader` 分配的是一个固定的空间。

### Step 3.5. Fork & Wait

这两个函数并不需要修改。

### Step 3.6. Exit

<img src="./img/Exit.png" width=600/>

`Exit` 函数中的修改只有一处，是关于函数调用的，不过多讨论。

### Step 3.7. 杂项

至此，有关进程创建和回收的修改已经介绍完毕，对于进程的生命周期而言，还缺少了对堆栈自动扩展过程的修改。其次，对于 `Text` 结构的修改还没有正式介绍，下面将依次展开。

#### Step 3.7.1 Text

<img src="./img/Text_h.png" width=600 />

在 `Text` 结构中，删除了两个数据成员 `x_caddr` 和 `x_daddr`，添加了一个数据成员 `x_physicalAddr`。

然后删除了 `Text::XFree` 中对盘交换区空间的释放，以及修改了 `Text::XccDec` 中对 `UserPageManager::FreeMemory` 的调用方式。

#### Step 3.7.2 Expand

`Expand` 函数用于修改进程图像大小，该函数不仅会在堆栈自动扩展中被调用，还会在 `Exec` 函数中调用。

<img src="./img/Expand.png" width=800/>

在连续的存储管理方式中，`Expand` 函数是通过先申请一块新的连续的内存空间，然后将原进程图像拷贝到这一块新申请的内存空间中，最后释放原来占用的内存来实现的。

显然，这种方式在离散化的存储管理方式中显得很麻烦。离散化存储管理方式以页框为单位对内存进行管理，而进程图像扩展也是以页框为单位进行扩展的。所以只需要按需申请或释放页框即可。

最后，由于 `Expand` 函数执行的是内存图像扩展任务，所以其也应该负责对用户页表的修改。所以在 `Expand` 的最后调用了 `MemoryDescriptor::MapToPageTable` 函数。

#### Step 3.7.3 SStack

<img src="./img/SStack.png" width=700/>

第一处修改是因为删除了 `MemoryDescriptor::EstablishUserPageTable` 函数，因此将错误检测功能单独提出来。

重点是第二处修改，由于 `SStack` 函数一定是一次扩展一张页框的空间用于栈区，所以这里简化了一点逻辑。，并没有像 `SBreak` 中一样进行判断。

#### Step 3.7.4 SBreak

<img src="./img/SBreak.png" width=800/>

这里需要分情况考虑，注意 `SBreak` 函数是用于对堆空间的扩展即可。

## Step 4. COW

> COW 即 copy-on-write，该机制的引入是为了减少 `fork` 系统调用的开销，避免不必要的复制操作。

与 Windows 提供的进程管理 API 不同，Unix 提供的 `fork` 和 `exec` 系统调用会在 `fork` 时复制父进程的内存，而在 `exec` 时又会释放占用的内存，并重新分配新程序的内存（Windows 则是直接创建一个运行指定程序的新进程）。

这种复制又释放的操作会带来很大的开销，试想如果有一个占用 n GB 内存的程序，在其中 `fork` 一个子进程的话则会完全复制这 n GB 的内存，如果子进程又接着执行了 `exec` 系统调用，那么这 n GB 的内存复制过程完全就是无意义的。

所以有了 COW 机制的出现，该机制在 `fork` 中并不为子进程分配完整的内存空间，而是使子进程和父进程共用一块内存。当共享页框的进程中有进程需要执行写入操作时，再分配内存给需要执行写入操作的进程。

解释完了为何要引入 COW，下面谈谈实现 COW 需要引入什么样的机制。

既然称为 *Copy-On-Write*，那么我们就要知道在哪里能跟踪到 write 的发生。这涉及到了一种异常处理机制 **Page Fault**。

Page Fault 在原系统中用于堆栈自动扩展 (实际上就是栈空间的自动扩展，堆空间的扩展由 `malloc/free` 调用 `sbrk` 完成)，Page Fault 通常会在访问未映射的虚拟内存地址、访问权限错误以及缺页时发生，而 COW 则正是利用访问权限错误引发的 Page Fault 异常来捕捉写操作。

总结一下，**Copy-On-Write 利用 Page Fault 异常在共享页框被写入时触发分配新页框的操作**。

最后，讨论如何实现 COW。

首先，需要将 `fork` 系统调用中的为子进程分配内存，并将父进程内存拷贝到子进程申请到的内存中的操作删除，将其替换为修改父进程所拥有物理页框的访问权限，增加物理页框的引用计数，以支持父子进程共享物理页框。

然后，需要在 `Exception` 的 `Page Fault` 异常处理机制中添加分配新页框，修改控制位的操作。

除此之外，还需要添加进程生命周期中其他阶段对 *Copy-On-Write* 的支持。如：`exec` 和 `exit` 中释放引用计数等，完善 COW 功能。

> 可以看到，上面讨论的简单实现机制中引入了引用计数的概念。这一概念在 `Text` 结构中已经有所体现。这里只是简单给出实现思路，舍弃了很多细节，详细的讨论在后续实现步骤中给出。

### Step 4.0. 引用计数

首先需要为页框添加引用计数功能，由于 copy-on-write 机制只涉及到用户空间，所以这里只在 `UserPageManager` 中添加了相应机制。

<img src="./img/cow1.png" width=500/>

引入引用计数之后，需要将所有的释放内存操作，改为先减少引用计数，再判断是否需要真正释放内存。如 `Expand`、`Exit` 等函数中都要做相应修改。

同时还需要修改 `MemoryDescriptor::MapToPageTable` 函数，以支持对共享页框的只读权限设置。

### Step 4.1. fork

有了引用计数支持之后，就可以进行下一步工作了。首先是 `fork` 系统调用时，不给子进程分配内存，而是与父进程共享内存，并添加引用计数。

<img src="./img/cow2.png" width=700/>

主要的修改是在 `NewProc` 函数中，如上图。

### Step 4.2. exception

copy-on-write 的重点是如何监测 write 的发生，并在 write 发生时分配相应内存。在这里，我们利用 Page Fault 特性，来跟踪 write。

主要的修改在 `Exception.cpp` 中，如下图：

<img src="./img/cow3.png" width=800 />
