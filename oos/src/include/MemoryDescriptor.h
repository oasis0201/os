#ifndef MEMORY_DESCRIPTOR_H
#define MEMORY_DESCRIPTOR_H

#include "PageTable.h"

class MemoryDescriptor
{
public:
    /* 8M - 2 PageTable，其中 0# 用户页表共用，1# 用户页表进程私有*/
    static const unsigned int  USER_SPACE_SIZE = 0x800000; // 用户空间大小

public:
    MemoryDescriptor();
    ~MemoryDescriptor();

public:
    /**
     * @brief 在内核页表区申请 1 页用于 1# 用户页表
     */
    void Initialize();

    /**
     * @brief 释放申请的空间
     */
    void Release();

    /**
     * @brief 完成 1# 用户页表的虚实地址映射
     */
    void MapToPageTable();

public:
    PageTable*      m_UserPageTableArray1; // 指向真正的 1# 用户页表线性地址
    /* 以下数据都是线性地址 */
    unsigned long	m_TextStartAddress;	/* 代码段起始地址 */
    unsigned long	m_TextSize;			/* 代码段长度 */

    unsigned long	m_DataStartAddress; /* 数据段起始地址 */
    unsigned long	m_DataSize;			/* 数据段长度 */

    unsigned long	m_StackSize;		/* 栈段长度 */
    //unsigned long	m_HeapSize;			/* 堆段长度 */
};

#endif
