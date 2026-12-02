#ifndef FONT16_H
#define FONT16_H

#include <stdint.h>

/* 16x16 单色字模：16 行 x 2 字节，行优先，每字节 MSB 为最左像素 */
#define FONT16_WIDTH  16
#define FONT16_HEIGHT 16
#define FONT16_BYTES  (FONT16_HEIGHT * 2)

typedef struct {
    uint32_t codepoint;             /* Unicode 码点 */
    uint8_t bitmap[FONT16_BYTES];   /* 点阵数据 */
} font16_glyph_t;

/**
 * @brief 按 Unicode 码点查找 16x16 字模。
 *
 * 字库仅包含项目所需字符：温 湿 度 ： ℃ % 空格 及数字 0~9。
 *
 * @param codepoint Unicode 码点（如 0x6E29 温、0x0030 数字0）。
 * @return 字模指针；未收录的字符返回 NULL。
 */
const font16_glyph_t *font16_get(uint32_t codepoint);

#endif /* FONT16_H */
