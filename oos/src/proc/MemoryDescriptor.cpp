#include "MemoryDescriptor.h"
#include "Kernel.h"
#include "PageManager.h"
#include "Machine.h"
#include "PageDirectory.h"
#include "Video.h"

void MemoryDescriptor::Initialize() {
    KernelPageManager& kpm = Kernel::Instance().GetKernelPageManager();

    unsigned long tmp;
    if (0 == kpm.AllocMemory(sizeof(PageTable), &tmp)) {
        Utility::Panic("md::Initialize() no memory for 1# user page table!");
    }
    this->m_UserPageTableArray1 = (PageTable*)(tmp + Machine::KERNEL_SPACE_START_ADDRESS);
}

void MemoryDescriptor::Release() {
    KernelPageManager& kpm = Kernel::Instance().GetKernelPageManager();
    if (this->m_UserPageTableArray1) {
        unsigned long tmp = (unsigned long)(this->m_UserPageTableArray1 - Machine::KERNEL_SPACE_START_ADDRESS);
        kpm.FreeMemory(sizeof(PageTable), &tmp);
        this->m_UserPageTableArray1 = NULL;
    }
}

void MemoryDescriptor::MapToPageTable()
{
    User& u = Kernel::Instance().GetUser();

    if(u.u_MemoryDescriptor.m_UserPageTableArray1 == NULL) {
        // Utility::Panic("MapToPageTable(): 1# user page table not found");
        return;
    }

    PageTable* pUserPageTable = Machine::Instance().GetUserPageTableArray();
    unsigned long* textAddr = NULL;
    if (u.u_procp->p_textp != NULL) {
        textAddr = u.u_procp->p_textp->x_physicalAddr;
    } else {
        return; // 此时还没有分配 text 结构！
    }

    // 清除 0# 用户页表的 present 标志
    for(unsigned long i = 0; i < PageTable::ENTRY_CNT_PER_PAGETABLE; ++i) {
        pUserPageTable[0].m_Entrys[i].m_Present = 0;
    }

    // 建立 1# 用户页表的映射关系
    unsigned int textStartIdx  = (m_TextStartAddress >> 12) - 0x400;
    unsigned int textEndIdx    = textStartIdx + (m_TextSize + PageManager::PAGE_SIZE - 1) / PageManager::PAGE_SIZE;
    unsigned int dataStartIdx  = textEndIdx;
    unsigned int dataEndIdx    = dataStartIdx + (m_DataSize + PageManager::PAGE_SIZE - 1) / PageManager::PAGE_SIZE;
    unsigned int stackStartIdx = PageTable::ENTRY_CNT_PER_PAGETABLE - (m_StackSize + PageManager::PAGE_SIZE - 1) / PageManager::PAGE_SIZE;

    UserPageManager& upm = Kernel::Instance().GetUserPageManager();
    for (unsigned int i = 0; i < PageTable::ENTRY_CNT_PER_PAGETABLE; ++i) {
        m_UserPageTableArray1->m_Entrys[i].m_Present = 0; //先清0

        if (i >= textStartIdx && i < textEndIdx) {
            m_UserPageTableArray1->m_Entrys[i].m_Present         = 1;
            m_UserPageTableArray1->m_Entrys[i].m_ReadWriter      = false;
            m_UserPageTableArray1->m_Entrys[i].m_PageBaseAddress = textAddr[i - textStartIdx] / PageManager::PAGE_SIZE;
        } else if (i >= dataStartIdx && i < dataEndIdx) {
            m_UserPageTableArray1->m_Entrys[i].m_Present         = 1;
            if (1 == upm.getReferenceCount(u.u_procp->p_pageFrameAddr[i - dataStartIdx + 1])) {
                m_UserPageTableArray1->m_Entrys[i].m_ReadWriter = true;
            } else {
                m_UserPageTableArray1->m_Entrys[i].m_ReadWriter = false;
            }
            m_UserPageTableArray1->m_Entrys[i].m_PageBaseAddress =
                u.u_procp->p_pageFrameAddr[i - dataStartIdx + 1] / PageManager::PAGE_SIZE;
        } else if (i >= stackStartIdx) {
            m_UserPageTableArray1->m_Entrys[i].m_Present         = 1;
            if (1 == upm.getReferenceCount(u.u_procp->p_pageFrameAddr[i - stackStartIdx + dataEndIdx - dataStartIdx + 1])) {
                m_UserPageTableArray1->m_Entrys[i].m_ReadWriter = true;
            } else {
                m_UserPageTableArray1->m_Entrys[i].m_ReadWriter = false;
            }
            m_UserPageTableArray1->m_Entrys[i].m_PageBaseAddress =
                u.u_procp->p_pageFrameAddr[i - stackStartIdx + dataEndIdx - dataStartIdx + 1] / PageManager::PAGE_SIZE;
        }
    }

    pUserPageTable[0].m_Entrys[0].m_Present = 1;
    pUserPageTable[0].m_Entrys[0].m_ReadWriter = 1;
    pUserPageTable[0].m_Entrys[0].m_PageBaseAddress = 0;
}
