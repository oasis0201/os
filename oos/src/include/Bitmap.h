#ifndef BITMAP_H
#define BITMAP_H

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

#endif
