/* types.h - tipos basicos (C89). En QL: int=4, short=2, long=4. */
#ifndef SC_TYPES_H
#define SC_TYPES_H

typedef unsigned char  u8;
typedef signed char    s8;
typedef unsigned short u16;
typedef short          s16;
#ifdef PLAT_QL
typedef unsigned long  u32;
typedef long           s32;
#else
typedef unsigned int   u32;   /* 32 bits en PC (long seria 64) */
typedef int            s32;
#endif

#endif
