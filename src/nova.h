#ifndef NOVA_H
#define NOVA_H

typedef unsigned char uint8;
typedef unsigned short uint16;
typedef unsigned int uint32;
typedef unsigned long long uint64;
typedef long long int64;
typedef unsigned long size_t;
typedef unsigned long uintptr_t;
#define NULL ((void *)0)
#define TRUE 1
#define FALSE 0
typedef int bool;

/* io.c / kernel.c */
static inline void outb(uint16 port, uint8 val) {
    __asm__ volatile("outb %0, %1" : : "a"(val), "Nd"(port));
}
static inline uint8 inb(uint16 port) {
    uint8 ret;
    __asm__ volatile("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}
static inline void io_wait(void) { outb(0x80, 0); }

void serial_init(void);
void serial_putc(char c);
void serial_print(const char *s);
void serial_print_u64(uint64 v);
void serial_print_hex(uint64 v);

void *memset(void *dst, int v, size_t n);
void *memcpy(void *dst, const void *src, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
char *strcpy(char *dst, const char *src);
char *strcat2(char *dst, const char *src);
void itoa(int64 v, char *buf);
void uitoa(uint64 v, char *buf);

/* framebuffer (kernel.c) */
struct fb_info {
    uint64 addr;
    uint32 pitch;
    uint32 width;
    uint32 height;
    uint8 bpp;
    int present;
};
extern struct fb_info fb;

/* pmm / heap */
void pmm_init(uint64 mb_info);
uint64 pmm_alloc_frame(void);
void pmm_free_frame(uint64 addr);
uint64 pmm_total_kb(void);
uint64 pmm_free_kb(void);
void heap_init(void);
void *kmalloc(size_t n);
void kfree(void *p);

/* time */
extern volatile uint64 timer_ticks; /* 100 Hz */
uint64 uptime_seconds(void);
void rtc_read(int *h, int *m, int *s);

/* keyboard: ring buffer of ASCII chars (kernel.c) */
int kbd_getchar(void); /* -1 if empty */

/* mouse state (kernel.c) */
extern volatile int mouse_x, mouse_y;
extern volatile uint8 mouse_buttons; /* bit0 L, bit1 R, bit2 M */
extern volatile int mouse_moved;

/* scheduler */
extern volatile uint64 counter_a, counter_b;
void scheduler_init(void);

/* ramfs */
#define RAMFS_MAX_FILES 16
#define RAMFS_NAME_LEN 28
#define RAMFS_DATA_LEN 512
struct ramfs_file {
    int used;
    char name[RAMFS_NAME_LEN];
    char data[RAMFS_DATA_LEN];
    uint32 size;
};
extern struct ramfs_file ramfs_files[RAMFS_MAX_FILES];
int ramfs_create(const char *name);
int ramfs_write(const char *name, const char *text);
struct ramfs_file *ramfs_find(const char *name);

/* gui.c */
void gui_main(void);
extern int theme_classic; /* 0 = NOVA Modern, 1 = Classic Mode */

#endif
