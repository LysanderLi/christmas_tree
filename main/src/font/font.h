#ifndef FONT_H
#define FONT_H

#include <stdint.h>

/* 24x24 单色字模：24 行 x 3 字节，行优先，每字节 MSB 为最左像素 */
#define FONT_WIDTH     24
#define FONT_HEIGHT    24
#define FONT_ROW_BYTES ((FONT_WIDTH + 7) / 8)
#define FONT_BYTES     (FONT_HEIGHT * FONT_ROW_BYTES)

/* 字符展开缓冲的上限（供 lcd 模块静态分配），不小于当前字模尺寸 */
#define FONT_MAX_WIDTH  24
#define FONT_MAX_HEIGHT 24

typedef struct {
    uint32_t codepoint;           /* Unicode 码点 */
    uint8_t bitmap[FONT_BYTES];   /* 点阵数据 */
} font_glyph_t;

/**
 * @brief 按 Unicode 码点查找 24x24 字模。
 *
 * 字库仅包含项目所需字符：温 湿 度 ： ℃ % 空格 及数字 0~9。
 *
 * @param codepoint Unicode 码点（如 0x6E29 温、0x0030 数字0）。
 * @return 字模指针；未收录的字符返回 NULL。
 */
const font_glyph_t *font_get(uint32_t codepoint);

#endif /* FONT_H */
