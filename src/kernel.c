/* NOVA OS kernel core: serial, multiboot2 parsing, PMM, heap, IDT/PIC/PIT,
 * PS/2 keyboard+mouse, preemptive round-robin scheduler, RAM filesystem.
 * Original code written for NOVA OS (no Linux/BSD/other kernel code). */
#include "nova.h"

/* ---------- small libc ---------- */
void *memset(void *dst, int v, size_t n) {
    uint8 *d = (uint8 *)dst;
    for (size_t i = 0; i < n; i++) d[i] = (uint8)v;
    return dst;
}
void *memcpy(void *dst, const void *src, size_t n) {
    uint8 *d = (uint8 *)dst; const uint8 *s = (const uint8 *)src;
    for (size_t i = 0; i < n; i++) d[i] = s[i];
    return dst;
}
int memcmp(const void *a, const void *b, size_t n) {
    const uint8 *x = a, *y = b;
    for (size_t i = 0; i < n; i++) if (x[i] != y[i]) return x[i] - y[i];
    return 0;
}
size_t strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
int strcmp(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return (uint8)*a - (uint8)*b;
}
int strncmp(const char *a, const char *b, size_t n) {
    for (size_t i = 0; i < n; i++) {
        if (a[i] != b[i] || !a[i]) return (uint8)a[i] - (uint8)b[i];
    }
    return 0;
}
char *strcpy(char *dst, const char *src) {
    size_t i = 0; while ((dst[i] = src[i])) i++;
    return dst;
}
char *strcat2(char *dst, const char *src) {
    size_t d = strlen(dst), i = 0;
    while ((dst[d + i] = src[i])) i++;
    return dst;
}
void uitoa(uint64 v, char *buf) {
    char tmp[24]; int i = 0, j = 0;
    if (v == 0) { buf[0] = '0'; buf[1] = 0; return; }
    while (v) { tmp[i++] = '0' + (v % 10); v /= 10; }
    while (i) buf[j++] = tmp[--i];
    buf[j] = 0;
}
void itoa(int64 v, char *buf) {
    if (v < 0) { buf[0] = '-'; uitoa((uint64)(-v), buf + 1); }
    else uitoa((uint64)v, buf);
}

/* ---------- serial (COM1) debug output ---------- */
#define SERIAL_PORT 0x3f8
void serial_init(void) {
    outb(SERIAL_PORT + 1, 0x00);
    outb(SERIAL_PORT + 3, 0x80);
    outb(SERIAL_PORT + 0, 0x01);
    outb(SERIAL_PORT + 1, 0x00);
    outb(SERIAL_PORT + 3, 0x03);
    outb(SERIAL_PORT + 2, 0xC7);
    outb(SERIAL_PORT + 4, 0x0B);
}
void serial_putc(char c) {
    while ((inb(SERIAL_PORT + 5) & 0x20) == 0) { }
    outb(SERIAL_PORT, (uint8)c);
}
void serial_print(const char *s) { while (*s) serial_putc(*s++); }
void serial_print_u64(uint64 v) { char b[24]; uitoa(v, b); serial_print(b); }
void serial_print_hex(uint64 v) {
    serial_print("0x");
    for (int i = 60; i >= 0; i -= 4) {
        int d = (v >> i) & 0xF;
        serial_putc(d < 10 ? '0' + d : 'a' + d - 10);
    }
}

/* ---------- multiboot2 parsing ---------- */
struct fb_info fb;
static uint64 mb_info_global;

struct mb_tag { uint32 type; uint32 size; };

/* ---------- physical memory manager (bitmap allocator) ---------- */
#define PMM_MAX_FRAMES 262144 /* cap at 1 GiB */
static uint8 pmm_bitmap[PMM_MAX_FRAMES / 8];
static uint32 pmm_frame_count;
extern uint8 kernel_start, kernel_end;

static void pmm_set(uint32 f) { pmm_bitmap[f / 8] |= (1 << (f % 8)); }
static void pmm_clear(uint32 f) { pmm_bitmap[f / 8] &= ~(1 << (f % 8)); }
static int pmm_test(uint32 f) { return (pmm_bitmap[f / 8] >> (f % 8)) & 1; }

void pmm_init(uint64 mb_info) {
    memset(pmm_bitmap, 0xFF, sizeof(pmm_bitmap)); /* everything used by default */
    uint64 top = 0;
    uint8 *p = (uint8 *)mb_info + 8;
    while (1) {
        struct mb_tag *tag = (struct mb_tag *)p;
        if (tag->type == 0) break;
        if (tag->type == 6) { /* memory map */
            uint32 entry_size = *(uint32 *)(p + 8);
            uint8 *e = p + 16;
            uint8 *end = p + tag->size;
            while (e + entry_size <= end) {
                uint64 base = *(uint64 *)e;
                uint64 len = *(uint64 *)(e + 8);
                uint32 type = *(uint32 *)(e + 16);
                if (base + len > top && type == 1) top = base + len;
                if (type == 1) {
                    uint64 first = (base + 0xFFF) / 0x1000;
                    uint64 last = (base + len) / 0x1000;
                    for (uint64 f = first; f < last && f < PMM_MAX_FRAMES; f++)
                        pmm_clear((uint32)f);
                }
                e += entry_size;
            }
        }
        p += (tag->size + 7) & ~7u;
    }
    if (top > 0x40000000ULL) top = 0x40000000ULL;
    pmm_frame_count = (uint32)(top / 0x1000);
    /* reserve frame 0 and everything up to kernel_end (kernel + tables + stacks) */
    uint64 kend = ((uint64)&kernel_end + 0xFFF) & ~0xFFFULL;
    for (uint64 f = 0; f < kend / 0x1000 && f < PMM_MAX_FRAMES; f++)
        pmm_set((uint32)f);
    serial_print("[pmm] frames: "); serial_print_u64(pmm_frame_count);
    serial_print(" free KB: "); serial_print_u64(pmm_free_kb()); serial_print("\n");
}
uint64 pmm_alloc_frame(void) {
    for (uint32 f = 0; f < pmm_frame_count; f++) {
        if (!pmm_test(f)) { pmm_set(f); return (uint64)f * 0x1000; }
    }
    return 0;
}
void pmm_free_frame(uint64 addr) {
    uint32 f = (uint32)(addr / 0x1000);
    if (f < PMM_MAX_FRAMES) pmm_clear(f);
}
uint64 pmm_total_kb(void) { return (uint64)pmm_frame_count * 4; }
uint64 pmm_free_kb(void) {
    uint64 free_frames = 0;
    for (uint32 f = 0; f < pmm_frame_count; f++) if (!pmm_test(f)) free_frames++;
    return free_frames * 4;
}

/* ---------- tiny heap (first-fit free list over a static arena) ---------- */
#define HEAP_SIZE (512 * 1024)
static uint8 heap_arena[HEAP_SIZE] __attribute__((aligned(16)));
struct heap_block { size_t size; int free; struct heap_block *next; };
static struct heap_block *heap_head;
void heap_init(void) {
    heap_head = (struct heap_block *)heap_arena;
    heap_head->size = HEAP_SIZE - sizeof(struct heap_block);
    heap_head->free = 1;
    heap_head->next = NULL;
}
void *kmalloc(size_t n) {
    if (!heap_head) return NULL;
    n = (n + 15) & ~15ULL;
    struct heap_block *b = heap_head;
    while (b) {
        if (b->free && b->size >= n) {
            if (b->size > n + sizeof(struct heap_block) + 16) {
                struct heap_block *nb = (struct heap_block *)((uint8 *)b + sizeof(struct heap_block) + n);
                nb->size = b->size - n - sizeof(struct heap_block);
                nb->free = 1;
                nb->next = b->next;
                b->next = nb;
                b->size = n;
            }
            b->free = 0;
            return (uint8 *)b + sizeof(struct heap_block);
        }
        b = b->next;
    }
    return NULL;
}
void kfree(void *p) {
    if (!p) return;
    struct heap_block *b = (struct heap_block *)((uint8 *)p - sizeof(struct heap_block));
    b->free = 1;
}

/* ---------- IDT / PIC / PIT ---------- */
struct idt_entry {
    uint16 off_low; uint16 selector; uint8 ist; uint8 type_attr;
    uint16 off_mid; uint32 off_high; uint32 zero;
} __attribute__((packed));
struct idt_ptr { uint16 limit; uint64 base; } __attribute__((packed));
static struct idt_entry idt[256];
extern void timer_isr(void), keyboard_isr(void), mouse_isr(void), exception_isr(void);

static void idt_set(int vec, void *handler) {
    uint64 a = (uint64)handler;
    idt[vec].off_low = a & 0xFFFF;
    idt[vec].selector = 0x08;
    idt[vec].ist = 0;
    idt[vec].type_attr = 0x8E;
    idt[vec].off_mid = (a >> 16) & 0xFFFF;
    idt[vec].off_high = (a >> 32) & 0xFFFFFFFF;
    idt[vec].zero = 0;
}
#define PIC1_CMD 0x20
#define PIC1_DATA 0x21
#define PIC2_CMD 0xA0
#define PIC2_DATA 0xA1
static void pic_eoi(int irq) {
    if (irq >= 8) outb(PIC2_CMD, 0x20);
    outb(PIC1_CMD, 0x20);
}
static void pic_remap(void) {
    outb(PIC1_CMD, 0x11); io_wait();
    outb(PIC2_CMD, 0x11); io_wait();
    outb(PIC1_DATA, 0x20); io_wait(); /* IRQ0-7  -> vectors 32-39 */
    outb(PIC2_DATA, 0x28); io_wait(); /* IRQ8-15 -> vectors 40-47 */
    outb(PIC1_DATA, 0x04); io_wait();
    outb(PIC2_DATA, 0x02); io_wait();
    outb(PIC1_DATA, 0x01); io_wait();
    outb(PIC2_DATA, 0x01); io_wait();
    outb(PIC1_DATA, 0xF8); /* enable IRQ0 (timer), IRQ1 (kbd), IRQ2 (cascade) */
    outb(PIC2_DATA, 0xEF); /* enable IRQ12 (mouse) */
}
static void pit_init(uint32 hz) {
    uint16 div = (uint16)(1193182 / hz);
    outb(0x43, 0x36);
    outb(0x40, div & 0xFF);
    outb(0x40, (div >> 8) & 0xFF);
}
static void idt_init(void) {
    memset(idt, 0, sizeof(idt));
    for (int i = 0; i < 32; i++) idt_set(i, exception_isr);
    idt_set(32, timer_isr);
    idt_set(33, keyboard_isr);
    idt_set(44, mouse_isr);
    struct idt_ptr p = { sizeof(idt) - 1, (uint64)idt };
    __asm__ volatile("lidt %0" : : "m"(p));
}
void exception_handler_c(void) {
    serial_print("[kernel] CPU EXCEPTION - halted\n");
    for (;;) { __asm__ volatile("cli; hlt"); }
}

/* ---------- timer / RTC ---------- */
volatile uint64 timer_ticks;
uint64 uptime_seconds(void) { return timer_ticks / 100; }
static uint8 cmos_read(uint8 reg) {
    outb(0x70, reg);
    return inb(0x71);
}
void rtc_read(int *h, int *m, int *s) {
    /* wait out update-in-progress, then read; convert BCD if needed */
    int tries = 100000;
    while ((cmos_read(0x0A) & 0x80) && --tries) { }
    uint8 sec = cmos_read(0x00), min = cmos_read(0x02), hour = cmos_read(0x04);
    uint8 regb = cmos_read(0x0B);
    if (!(regb & 0x04)) {
        sec = (sec & 0x0F) + (sec >> 4) * 10;
        min = (min & 0x0F) + (min >> 4) * 10;
        hour = ((hour & 0x0F) + ((hour & 0x70) >> 4) * 10) | (hour & 0x80);
    }
    if (!(regb & 0x02) && (hour & 0x80)) hour = ((hour & 0x7F) + 12) % 24;
    hour &= 0x7F;
    *h = hour; *m = min; *s = sec;
}

/* ---------- scheduler (preemptive round-robin kernel threads) ---------- */
volatile uint64 counter_a, counter_b;
struct thread { uint64 rsp; };
static struct thread threads[3]; /* 0 = main/GUI, 1 = worker A, 2 = worker B */
static int current_thread;
static int sched_ready;
static uint8 stack_a[16384] __attribute__((aligned(16)));
static uint8 stack_b[16384] __attribute__((aligned(16)));

static void worker_a(void) {
    for (;;) {
        counter_a++;
        for (volatile int i = 0; i < 300000; i++) { }
    }
}
static void worker_b(void) {
    for (;;) {
        counter_b++;
        for (volatile int i = 0; i < 300000; i++) { }
    }
}
static uint64 thread_frame(uint8 *stack, size_t size, void (*entry)(void)) {
    uint64 *sp = (uint64 *)(stack + size);
    *--sp = 0x10;                 /* SS */
    *--sp = (uint64)(stack + size); /* RSP after iret */
    *--sp = 0x202;                /* RFLAGS (IF on) */
    *--sp = 0x08;                 /* CS */
    *--sp = (uint64)entry;        /* RIP */
    for (int i = 0; i < 15; i++) *--sp = 0; /* r15..rax pop area */
    return (uint64)sp;
}
void scheduler_init(void) {
    threads[1].rsp = thread_frame(stack_a, sizeof(stack_a), worker_a);
    threads[2].rsp = thread_frame(stack_b, sizeof(stack_b), worker_b);
    current_thread = 0;
    sched_ready = 1;
    serial_print("[sched] 3 kernel threads (main + 2 workers), round-robin 50ms\n");
}
/* called from timer_isr with the interrupted stack pointer; returns the
 * stack pointer to resume. Sends the timer EOI here. */
uint64 schedule_from_irq(uint64 rsp) {
    timer_ticks++;
    pic_eoi(0);
    if (!sched_ready) return rsp;
    if (timer_ticks % 5 != 0) return rsp; /* switch every 50 ms */
    threads[current_thread].rsp = rsp;
    current_thread = (current_thread + 1) % 3;
    return threads[current_thread].rsp;
}

/* ---------- PS/2 keyboard ---------- */
static volatile char kbd_buf[256];
static volatile int kbd_head, kbd_tail;
static int kbd_shift;
static const char kbd_map[128] = {
    0,27,'1','2','3','4','5','6','7','8','9','0','-','=', '\b','\t',
    'q','w','e','r','t','y','u','i','o','p','[',']','\n',0,'a','s',
    'd','f','g','h','j','k','l',';','\'','`',0,'\\','z','x','c','v',
    'b','n','m',',','.','/',0,'*',0,' '
};
static const char kbd_map_shift[128] = {
    0,27,'!','@','#','$','%','^','&','*','(',')','_','+', '\b','\t',
    'Q','W','E','R','T','Y','U','I','O','P','{','}','\n',0,'A','S',
    'D','F','G','H','J','K','L',':','"','~',0,'|','Z','X','C','V',
    'B','N','M','<','>','?',0,'*',0,' '
};
void keyboard_handler_c(void) {
    uint8 sc = inb(0x60);
    pic_eoi(1);
    if (sc == 0x2A || sc == 0x36) { kbd_shift = 1; return; }
    if (sc == 0xAA || sc == 0xB6) { kbd_shift = 0; return; }
    if (sc & 0x80) return;
    char c = kbd_shift ? kbd_map_shift[sc & 0x7F] : kbd_map[sc & 0x7F];
    if (c) {
        int next = (kbd_head + 1) % 256;
        if (next != kbd_tail) { kbd_buf[kbd_head] = c; kbd_head = next; }
    }
}
int kbd_getchar(void) {
    if (kbd_tail == kbd_head) return -1;
    char c = kbd_buf[kbd_tail];
    kbd_tail = (kbd_tail + 1) % 256;
    return c;
}

/* ---------- PS/2 mouse ---------- */
volatile int mouse_x = 100, mouse_y = 100;
volatile uint8 mouse_buttons;
volatile int mouse_moved;
static uint8 mouse_cycle;
static uint8 mouse_packet[3];
static void mouse_wait(int type) { /* 0 = wait to write, 1 = wait to read */
    int timeout = 100000;
    if (type == 0) { while (--timeout && (inb(0x64) & 2)) { } }
    else { while (--timeout && !(inb(0x64) & 1)) { } }
}
static void mouse_write(uint8 v) { mouse_wait(0); outb(0x64, 0xD4); mouse_wait(0); outb(0x60, v); }
static uint8 mouse_read(void) { mouse_wait(1); return inb(0x60); }
static void mouse_init(void) {
    mouse_wait(0); outb(0x64, 0xA8);              /* enable aux device */
    mouse_wait(0); outb(0x64, 0x20);              /* get compaq status */
    uint8 status = mouse_read();
    status |= 2;                                   /* enable IRQ12 */
    status &= ~(1 << 5);                           /* enable mouse clock */
    mouse_wait(0); outb(0x64, 0x60);
    mouse_wait(0); outb(0x60, status);
    mouse_write(0xF6); mouse_read();               /* set defaults */
    mouse_write(0xF4); mouse_read();               /* enable data reporting */
    serial_print("[mouse] PS/2 mouse enabled\n");
}
void mouse_handler_c(void) {
    uint8 data = inb(0x60);
    pic_eoi(12);
    if (mouse_cycle == 0) {
        if (!(data & 0x08)) return; /* sync bit */
        mouse_packet[0] = data; mouse_cycle = 1; return;
    }
    if (mouse_cycle == 1) { mouse_packet[1] = data; mouse_cycle = 2; return; }
    mouse_packet[2] = data; mouse_cycle = 0;
    int dx = mouse_packet[1];
    int dy = mouse_packet[2];
    if (mouse_packet[0] & 0x10) dx -= 256;
    if (mouse_packet[0] & 0x20) dy -= 256;
    mouse_buttons = mouse_packet[0] & 0x07;
    mouse_x += dx;
    mouse_y -= dy;
    if (mouse_x < 0) mouse_x = 0;
    if (mouse_y < 0) mouse_y = 0;
    if (fb.present) {
        if (mouse_x > (int)fb.width - 1) mouse_x = fb.width - 1;
        if (mouse_y > (int)fb.height - 1) mouse_y = fb.height - 1;
    }
    mouse_moved = 1;
}

/* ---------- RAM filesystem ---------- */
struct ramfs_file ramfs_files[RAMFS_MAX_FILES];
struct ramfs_file *ramfs_find(const char *name) {
    for (int i = 0; i < RAMFS_MAX_FILES; i++)
        if (ramfs_files[i].used && strcmp(ramfs_files[i].name, name) == 0)
            return &ramfs_files[i];
    return NULL;
}
int ramfs_create(const char *name) {
    if (ramfs_find(name)) return 0;
    for (int i = 0; i < RAMFS_MAX_FILES; i++) {
        if (!ramfs_files[i].used) {
            ramfs_files[i].used = 1;
            strcpy(ramfs_files[i].name, name);
            ramfs_files[i].data[0] = 0;
            ramfs_files[i].size = 0;
            return 1;
        }
    }
    return -1;
}
int ramfs_write(const char *name, const char *text) {
    struct ramfs_file *f = ramfs_find(name);
    if (!f) { if (ramfs_create(name) < 0) return -1; f = ramfs_find(name); }
    size_t n = strlen(text);
    if (n > RAMFS_DATA_LEN - 1) n = RAMFS_DATA_LEN - 1;
    memcpy(f->data, text, n);
    f->data[n] = 0;
    f->size = (uint32)n;
    return 0;
}
/* syscall-style interface: internal API table standing in for int 0x80-style
 * calls. NOTE: ring-3 user mode separation is NOT implemented yet (see
 * PROGRESS.md); these wrappers are the boundary where it will sit. */
int sys_create(const char *name) { return ramfs_create(name); }
int sys_write(const char *name, const char *text) { return ramfs_write(name, text); }
struct ramfs_file *sys_open_read(const char *name) { return ramfs_find(name); }
static void ramfs_init(void) {
    ramfs_write("readme.txt", "Welcome to NOVA OS. Type 'help' in the terminal.");
    ramfs_write("about.txt", "NOVA OS - an original hobby kernel, written from scratch in C and assembly.");
}

/* ---------- kernel entry ---------- */
void kernel_main(uint64 mb_info) {
    mb_info_global = mb_info;
    serial_init();
    serial_print("\n=== NOVA OS kernel starting ===\n");

    /* parse framebuffer tag */
    fb.present = 0;
    uint8 *p = (uint8 *)mb_info + 8;
    while (1) {
        struct mb_tag *tag = (struct mb_tag *)p;
        if (tag->type == 0) break;
        if (tag->type == 8) {
            fb.addr = *(uint64 *)(p + 8);
            fb.pitch = *(uint32 *)(p + 16);
            fb.width = *(uint32 *)(p + 20);
            fb.height = *(uint32 *)(p + 24);
            fb.bpp = *(uint8 *)(p + 28);
            fb.present = 1;
            serial_print("[fb] "); serial_print_u64(fb.width); serial_putc('x');
            serial_print_u64(fb.height); serial_putc('x'); serial_print_u64(fb.bpp);
            serial_print(" addr="); serial_print_hex(fb.addr); serial_print("\n");
        }
        p += (tag->size + 7) & ~7u;
    }
    pmm_init(mb_info_global);
    heap_init();
    ramfs_init();
    idt_init();
    pic_remap();
    pit_init(100);
    mouse_init();
    scheduler_init();
    __asm__ volatile("sti");
    serial_print("[kernel] interrupts on, entering GUI\n");
    if (!fb.present) {
        serial_print("[kernel] FATAL: no framebuffer tag from bootloader\n");
        for (;;) { __asm__ volatile("hlt"); }
    }
    gui_main();
    for (;;) { __asm__ volatile("hlt"); }
}
