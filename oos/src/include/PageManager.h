#ifndef PAGE_MANAGER_H
#define PAGE_MANAGER_H

#include "Bitmap.h"

class PageManager
{
public:
    /* static member */
    static unsigned int PHY_MEM_SIZE; // 物理内存大小，系统启动时根据物理内存大小设置

    /* static const member */
    static const unsigned int PAGE_SIZE             = 0x1000;   /* 物理内存页大小 */
    static const unsigned int MEMORY_MAP_ARRAY_SIZE = 0x200;    /* 最多可分配 512 个对象 */
    static const unsigned int KERNEL_MEM_START_ADDR = 0x100000; /* 内核映像从 1M 物理内存开始 */
    static const unsigned int KERNEL_SIZE           = 0x80000;  /* 内核映像大小限制(一般二进制映像远不会到512K大小) */

    /* Functions */
public:
    PageManager();
    virtual ~PageManager();

    /**
     * @brief  完成对 bitmap 的初始化
     * @return 0 (GCC likes it ~)
     */
    int Initialize();

    /**
     * @brief   物理内存分配
     * @details 以物理页框为单位分配物理内存
     * @param   size                    分配的物理页框数
     * @param   physicalPageFrameAddr   存储分配到的物理页框起始地址（相对于 bitmap 管理的物理页框而言）
     * @return  成功分配的物理页框数，若无法完全分配则返回 0
     */
    unsigned long AllocMemory(unsigned long size, unsigned long *physicalPageFrameAddr);

    /**
     * @brief   物理内存回收
     * @details 以物理页框为单位回收物理内存
     * @param   size                    回收的物理页框数
     * @param   physicalPageFrameAddr   存储待回收的物理页框起始地址（相对于 bitmap 管理的物理页框而言）
     * @return  成功回收的物理页框数（总能成功，一般不检查）
     */
    unsigned long FreeMemory(unsigned long size, unsigned long *physicalPageFrameAddr);

    /* Members */
public:
    Bitmap bitmap;
};

class KernelPageManager : public PageManager
{
public:
    /*
     * 物理地址 0x200000 被用于 PageDirectory,
     * 物理地址 0x201000 被用于内核页表,
     * 物理地址 0x202000 与 0x203000 用于用户程序页表.
     * 物理地址 0x204000 与 0x205000 用于存储 PEParser: sectionHeader
     */
    static const unsigned int KERNEL_PAGE_POOL_START_ADDR = 0x200000 + 0x2000 + 0x2000 + 0x2000;
    static const unsigned int KERNEL_PAGE_POOL_SIZE       = 0x200000 - 0x6000;

public:
    KernelPageManager();

    /**
     * @brief 初始化位示图，设置位示图管理页框数
     */
    int Initialize();

    /**
     * @brief   物理内存分配
     * @details 以字节为单位分配物理内存
     * @param   size                    分配的字节数（需要以 4K 字节为边界向上取整）
     * @param   physicalPageFrameAddr   存储分配到的物理页框起始地址（真实物理空间地址）
     * @return  成功分配的物理页框数，若无法完全分配则返回 0
     */
    unsigned long AllocMemory(unsigned long size, unsigned long *physicalPageFrameAddr);

    /**
     * @brief   物理内存回收
     * @details 以字节为单位回收物理内存
     * @param   size                    回收的字节数（需要以 4K 字节为边界向上取整）
     * @param   physicalPageFrameAddr   存储待回收的物理页框起始地址（真实物理空间地址）
     * @return  成功回收的物理页框数（总能成功，一般不检查）
     */
    unsigned long FreeMemory(unsigned long size, unsigned long *physicalPageFrameAddr);
};

class UserPageManager : public PageManager
{
public:
    /* static const member */
    static const unsigned int USER_PAGE_POOL_START_ADDR = 0x400000; /* 用户物理内存区域起始地址 */
    /* static member */
    static unsigned int USER_PAGE_POOL_SIZE; /* 用户物理内存区域大小：由内核初始化时进行设置 */

public:
    UserPageManager();

    /**
     * @brief 初始化位示图，设置位示图管理页框数
     */
    int Initialize();

    /**
     * @brief   物理内存分配
     * @details 以字节为单位分配物理内存
     * @param   size                    分配的字节数（需要以 4K 字节为边界向上取整）
     * @param   physicalPageFrameAddr   存储分配到的物理页框起始地址（真实物理空间地址）
     * @return  成功分配的物理页框数，若无法完全分配则返回 0
     */
    unsigned long AllocMemory(unsigned long size, unsigned long *physicalPageFrameAddr);

    /**
     * @brief   物理内存回收
     * @details 以字节为单位回收物理内存
     * @param   size                    回收的字节数（需要以 4K 字节为边界向上取整）
     * @param   physicalPageFrameAddr   存储待回收的物理页框起始地址（真实物理空间地址）
     * @return  成功回收的物理页框数（总能成功，一般不检查）
     */
    unsigned long FreeMemory(unsigned long size, unsigned long *physicalPageFrameAddr);

    /**
     * @brief  根据物理页框号，增加对应的引用计数器
     * @param  physicalPageFrameAddr 物理页框首地址
     * @return void
     */
    void incrementReferenceCount(unsigned long physicalPageFrameAddr);

    /**
     * @brief  根据物理页框号，减少对应的引用计数器
     * @param  physicalPageFrameAddr 物理页框首地址
     * @return 递减后的引用计数
     */
    unsigned char decrementReferenceCount(unsigned long physicalPageFrameAddr);

    /**
     * @brief  获取指定物理页框的引用计数
     * @param  physicalPageFrameAddr 物理页框首地址
     * @return 该页框的引用计数
     */
    unsigned char getReferenceCount(unsigned long physicalPageFrameAddr);

private:
    // 由于系统最多只存在 100 个进程，所以使用 unsigned char 来存储共享进程数
    // 0x2000 = 8K => 对应完整的 32M 物理空间
    unsigned char m_sharedProcessCnt[0x2000]; // 用户空间物理页框共享进程计数器
};

#endif
