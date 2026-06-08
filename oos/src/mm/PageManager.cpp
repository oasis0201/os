#include "PageManager.h"

unsigned int PageManager::PHY_MEM_SIZE;
unsigned int UserPageManager::USER_PAGE_POOL_SIZE;

PageManager::PageManager() {
}

int PageManager::Initialize() {
    for (unsigned int i = 0; i < BITMAP_MAX_SIZE / 8; ++i) {
        this->bitmap.m_bitmap[i] = 0;
    }
    return 0;
}

unsigned long PageManager::AllocMemory(unsigned long size, unsigned long* physicalPageFrameAddr) {
    unsigned long cnt = 0;
    for (unsigned long i = 0; i < bitmap.m_size && cnt < size; ++i) {
        unsigned long byteIdx = i >> 3;
        unsigned long bitIdx  = i & 0x7;
        if (((bitmap.m_bitmap[byteIdx] >> bitIdx) & 1) == 0) {
            bitmap.m_bitmap[byteIdx]    |= (1 << bitIdx);
            physicalPageFrameAddr[cnt++] = i << 12;
        }
    }

    if (cnt < size) {
        FreeMemory(cnt, physicalPageFrameAddr);
        cnt = 0;
    }

    return cnt;
}

unsigned long PageManager::FreeMemory(unsigned long size, unsigned long* physicalPageFrameAddr) {
    unsigned long cnt = 0;
    for (unsigned long i = 0; i < size; ++i, ++cnt) {
        unsigned long byteIdx     = (physicalPageFrameAddr[i] >> 12) >> 3;
        unsigned long bitIdx      = (physicalPageFrameAddr[i] >> 12) & 0x7;
        bitmap.m_bitmap[byteIdx] &= ~(1 << bitIdx);
    }

    return cnt;
}

PageManager::~PageManager() {
}

KernelPageManager::KernelPageManager() : PageManager() {
}

int KernelPageManager::Initialize() {
    PageManager::Initialize();
    // 设置 Kernel Page Manager 的 bitmap 可以管理的最大页框数
    this->bitmap.m_size = KERNEL_PAGE_POOL_SIZE >> 12;

    return 0;
}

unsigned long KernelPageManager::AllocMemory(unsigned long size, unsigned long* physicalPageFrameAddr) {
    unsigned long cnt = PageManager::AllocMemory((size + (PAGE_SIZE - 1)) >> 12, physicalPageFrameAddr);
    for (unsigned long i = 0; i < cnt; ++i) {
        physicalPageFrameAddr[i] += KERNEL_PAGE_POOL_START_ADDR;
    }
    return cnt;
}

unsigned long KernelPageManager::FreeMemory(unsigned long size, unsigned long* physicalPageFrameAddr) {
    unsigned long cnt = (size + (PAGE_SIZE - 1)) >> 12;
    for (unsigned long i = 0; i < cnt; ++i) {
        physicalPageFrameAddr[i] -= KERNEL_PAGE_POOL_START_ADDR;
    }
    return PageManager::FreeMemory(cnt, physicalPageFrameAddr);
}

UserPageManager::UserPageManager(): PageManager() {
}

int UserPageManager::Initialize() {
    PageManager::Initialize();
    // 设置 User Page Manager 可以管理的最大页框数
    this->bitmap.m_size = USER_PAGE_POOL_SIZE >> 12;

    // 清零引用计数器
    for (unsigned long i = 0; i < 0x2000; ++i) {
        this->m_sharedProcessCnt[i] = 0;
    }

    return 0;
}

unsigned long UserPageManager::AllocMemory(unsigned long size, unsigned long* physicalPageFrameAddr) {
    unsigned long cnt = PageManager::AllocMemory((size + (PAGE_SIZE - 1)) >> 12, physicalPageFrameAddr);
    for (unsigned long i = 0; i < cnt; ++i) {
        physicalPageFrameAddr[i] += USER_PAGE_POOL_START_ADDR;
        this->incrementReferenceCount(physicalPageFrameAddr[i]);
    }
    return cnt;
}

unsigned long UserPageManager::FreeMemory(unsigned long size, unsigned long* physicalPageFrameAddr) {
    unsigned long cnt = (size + (PAGE_SIZE - 1)) >> 12;
    for (unsigned long i = 0; i < cnt; ++i) {
        physicalPageFrameAddr[i] -= USER_PAGE_POOL_START_ADDR;
    }
    return PageManager::FreeMemory(cnt, physicalPageFrameAddr);
}

void UserPageManager::incrementReferenceCount(unsigned long physicalPageFrameAddr) {
    unsigned long index = physicalPageFrameAddr / PageManager::PAGE_SIZE;
    this->m_sharedProcessCnt[index]++;
}

unsigned char UserPageManager::decrementReferenceCount(unsigned long physicalPageFrameAddr) {
    unsigned long index = physicalPageFrameAddr / PageManager::PAGE_SIZE;
    return --this->m_sharedProcessCnt[index];
}

unsigned char UserPageManager::getReferenceCount(unsigned long physicalPageFrameAddr) {
    unsigned long index = physicalPageFrameAddr / PageManager::PAGE_SIZE;
    return this->m_sharedProcessCnt[index];
}
