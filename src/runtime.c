#include <stddef.h>
void *memset(void *dst, int value, size_t size) {
    unsigned char *out = dst;
    for (size_t i=0;i<size;i++) out[i] = (unsigned char)value;
    return dst;
}
void __aeabi_memclr(void *dst, size_t size) { memset(dst,0,size); }
void __aeabi_memclr4(void *dst, size_t size) { memset(dst,0,size); }
void __aeabi_memclr8(void *dst, size_t size) { memset(dst,0,size); }
void *memcpy(void *dst, const void *src, size_t size) {
    unsigned char *out = dst;
    const unsigned char *in = src;
    for (size_t i=0;i<size;i++) out[i] = in[i];
    return dst;
}
void __aeabi_memcpy(void *dst, const void *src, size_t size) { memcpy(dst,src,size); }
void __aeabi_memcpy4(void *dst, const void *src, size_t size) { memcpy(dst,src,size); }
