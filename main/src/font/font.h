#ifndef FONT_H
#define FONT_H

#include <stdint.h>

/* 混合宽度单色字模，统一高 24：
 * - 汉字/符号 24x24（3 字节/行）
 * - 数字/横杠 12x24（2 字节/行，取 24px 渲染的中间 12 列）
 * 行优先，每字节 MSB 为最左像素；bitmap 按最大尺寸分配。 */
#define FONT_HEIGHT    24
#define FONT_MAX_WIDTH 24
#define FONT_ROW_BYTES ((FONT_MAX_WIDTH + 7) / 8)
#define FONT_BYTES     (FONT_HEIGHT * FONT_ROW_BYTES)

/* 半宽数字字模宽度（数字容器按此计算） */
#define FONT_DIGIT_WIDTH 12

typedef struct {
    uint32_t codepoint;           /* Unicode 码点 */
    uint8_t  width;               /* 实际像素宽度：24 或 12 */
    uint8_t  bitmap[FONT_BYTES];  /* 点阵数据，行字节数 = (width+7)/8 */
} font_glyph_t;

/**
 * @brief 按 Unicode 码点查找字模。
 *
 * 字库仅包含项目所需字符：温 湿 度 ： ℃ % 空格（24 宽）
 * 及数字 0~9、横杠 -（12 宽）。
 *
 * @param codepoint Unicode 码点（如 0x6E29 温、0x0030 数字0）。
 * @return 字模指针；未收录的字符返回 NULL。
 */
const font_glyph_t *font_get(uint32_t codepoint);

#endif /* FONT_H */
