#pragma once
enum { MAX_FRAMES=120, MAX_TILE=128*128*4 };
typedef struct {
    uint32_t magic,side,preferred,count,ms[MAX_FRAMES];
} TileHeader;
#ifndef __cplusplus
int decode_tile(BYTE *,DWORD,int,TileHeader *,BYTE *);
#endif
