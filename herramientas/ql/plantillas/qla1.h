/* qla1.h - lector de QLA1 (imagen) y QLBD (paquete) generados por herramientas/ql/graficos/qlgfx.py.
 * C89, big-endian (como el QL; en el PC se leen byte a byte, sin depender del orden de la maquina).
 * Referencia en C: la version rapida para pantalla (movem.l) se hace con c-a-68k si el perfil lo pide.
 *
 * QLA1: 32 bytes: "QLA1", u16 tam_cab, u16 flags (bit0 = hay mascara), u16 ancho, u16 alto, u16 stride (bytes por fila),
 *       u8 modo (4|8), u8 bpp, u8 ncolores, u8 indice_transparente, u32 bytes_pantalla, u32 bytes_mascara, u32 crc32, u16 0;
 *       luego pantalla (alto x stride, palabras del ZX8301) y mascara (alto x ((ancho+7)/8) bytes, bit 7 = pixel izquierdo, 1 = opaco).
 * QLBD: "QLBD", u16 n, u16 1, n x (u16 clave, u16 0, u32 desplazamiento, u32 longitud) y los QLA1 a continuacion.
 */
#ifndef QLA1_H
#define QLA1_H
typedef unsigned char qla_u8;
typedef struct { const qla_u8 *scr, *mask; int w, h, stride, mode, mstride; } QlaImg;

/* d = bytes de un QLA1 completo (en memoria). 0 = ok, <0 = error (-1 firma, -2 cabecera/tamano). */
int qla_parse(const qla_u8 *d, long len, QlaImg *im);
/* Busca la imagen de clave k en un QLBD ya cargado en memoria; devuelve su QLA1 en *p y su longitud, o 0 si no esta. */
long qla_bundle_find(const qla_u8 *bd, long len, int key, const qla_u8 **p);
/* Copia la imagen a la pantalla (128 bytes por linea) en (x, y) respetando la mascara.
 * x debe ser multiplo de 4 (modo 8) u 8 (modo 4); si no, devuelve -3 sin dibujar. Recorta por la derecha/abajo. */
int qla_blit(const QlaImg *im, qla_u8 *screen, int x, int y);
#endif
