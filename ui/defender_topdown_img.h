#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DEFENDER_TOPDOWN_W 212u
#define DEFENDER_TOPDOWN_H 452u

/* Allocates and decodes the Tasman Blue + Fuji White roof L663 Defender 110
   top-down graphic into a caller-freed ARGB8888 (B,G,R,A) buffer of size
   DEFENDER_TOPDOWN_W * DEFENDER_TOPDOWN_H * 4 bytes. Returns NULL on OOM. */
uint8_t *defender_topdown_decode_argb8888(void);

#ifdef __cplusplus
}
#endif
