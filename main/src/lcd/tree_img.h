#ifndef TREE_IMG_H
#define TREE_IMG_H

#include <stdint.h>

/* 72x96 单色线框圣诞树（星 + 三层树冠 + 树干），行优先，MSB 为最左像素 */
#define TREE_IMG_WIDTH     72
#define TREE_IMG_HEIGHT    96
#define TREE_IMG_ROW_BYTES ((TREE_IMG_WIDTH + 7) / 8)

extern const uint8_t tree_img_bitmap[TREE_IMG_HEIGHT * TREE_IMG_ROW_BYTES];

#endif /* TREE_IMG_H */
