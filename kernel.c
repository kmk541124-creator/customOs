#define VGA_WIDTH  80
#define VGA_HEIGHT 25

static inline void outb(unsigned short port, unsigned char val){
    __asm__ volatile ("out %0, %1" : : "a"(val), "Nd"(port));
}   


struct gdt_entry
{
    unsigned short limit_low;
    unsigned short base_low;
    unsigned char  base_mid;
    unsigned char  access;
    unsigned char  gran;
    unsigned char  base_high;
} __attribute__((packed));


struct idt_entry{
    unsigned short offset_low;
    unsigned short selector;
    unsigned char zero;
    unsigned char type_attr;
    unsigned short offset_high;
} __attribute__((packed));

struct idt_ptr {
    unsigned short limit;
    unsigned int base;
} __attribute__((packed));

static struct idt_entry idt[256];
static struct idt_ptr ip;


static void idt_set(int n, unsigned int handler){
    idt[n].offset_low = handler & 0xFFFF;
    idt[n].selector    = 0x08;
    idt[n].zero        = 0;
    idt[n].type_attr   = 0x8E;
    idt[n].offset_high = (handler >> 16) & 0xFFFF;
}

static void pic_remap(void) {
    outb(0x20, 0x11);
    outb(0xA0, 0x11);
    outb(0x21, 0x20);
    outb(0xA1, 0x28);
    outb(0x21, 0x04);
    outb(0xA1, 0x02);
    outb(0x21, 0x01);
    outb(0xA1, 0x01);
    outb(0x21, 0xFC);
    outb(0xA1, 0xFF);
}

struct gdt_ptr {
    unsigned short limit;
    unsigned int   base;
} __attribute__((packed));

static struct gdt_entry gdt[3];
static struct gdt_ptr gp;


static inline char inb(unsigned short port){
    unsigned char ret;
    __asm__ volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static const char scancode_map[128] = {
    0, 27, '1','2','3','4','5','6','7','8','9','0','-','=','\b',
    '\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',
    0, 'a','s','d','f','g','h','j','k','l',';','\'','`',
    0, '\\','z','x','c','v','b','n','m',',','.','/', 0,
    '*', 0, ' '
};

static const char scancode_map_shift[128] = {
    0, 27, '!','@','#','$','%','^','&','*','(',')','_','+','\b',
    '\t','Q','W','E','R','T','Y','U','I','O','P','{','}','\n',
    0, 'A','S','D','F','G','H','J','K','L',':','"','~',
    0, '|','Z','X','C','V','B','N','M','<','>','?', 0,
    '*', 0, ' '
};


static void gdt_set(int i, unsigned int base, unsigned int limit, unsigned char access, unsigned char gran){
    gdt[i].base_low  = base & 0xFFFF;
    gdt[i].base_mid  = (base >> 16) & 0xFF;
    gdt[i].base_high = (base >> 24) & 0xFF;
    gdt[i].limit_low = limit & 0xFFFF;
    gdt[i].gran      = ((limit >> 16) & 0x0F) | (gran & 0xF0);
    gdt[i].access    = access;
}

void gdt_init(void) {
    gdt_set(0, 0, 0, 0, 0);
    gdt_set(1, 0, 0xFFFFFFFF, 0x9A, 0xCF);
    gdt_set(2, 0, 0xFFFFFFFF, 0x92, 0xCF);
    gp.limit = sizeof(gdt) - 1;
    gp.base  = (unsigned int)&gdt;
    __asm__ volatile (
        "lgdt %0\n"
        "mov $0x10, %%ax\n"
        "mov %%ax, %%ds\n"
        "mov %%ax, %%es\n"
        "mov %%ax, %%fs\n"
        "mov %%ax, %%gs\n"
        "mov %%ax, %%ss\n"
        "ljmp $0x08, $1f\n"
        "1:\n"
        : : "m"(gp) : "eax", "memory");
}

static volatile unsigned short* vag = (unsigned short*) 0xB8000;
static int row = 0;
static int col = 0;
static unsigned char color = 0x0F;
static int shift = 0;

static void move_cusor(void) {
    unsigned short pos = row * VGA_WIDTH + col;
    outb(0x3D4, 0x0F);  
    outb(0x3D5, (unsigned char)(pos & 0xFF));
    outb(0x3D4, 0x0E);
    outb(0x3D5, (unsigned char)(pos >> 8));
}

char get_key(void){
    while(1) {
        if(inb(0x64) & 1){
            unsigned char sc = inb(0x60);
            if(sc == 0x2A || sc == 0x36){ shift = 1; continue; }
            if(sc == 0xAA || sc == 0xB6) {shift = 0; continue;}
            if(sc == 0xCB){if(col == 0){row--; col = VGA_WIDTH;} else {col--;} move_cusor();}
            if(sc == 0xCD){if(col == VGA_WIDTH){row++; col = 0;} else {col++;} move_cusor();}
            if (sc & 0x80) continue;
            char c;
            if(shift){
                c = scancode_map_shift[sc];
            }else {
                c = scancode_map[sc];
            }
            if (c) return c;
        }
    }
}





static unsigned short make_cell(char c, unsigned char cell_color) {
    return (cell_color << 8) | (unsigned char) c;
}



void set_color(unsigned char fg, unsigned char bg) {
    color = (bg << 4) | fg;
}

void clear_screen(void){
    for(int i = 0; i != VGA_WIDTH * VGA_HEIGHT; i++){
        vag[i] = make_cell(' ', color);
    }
    row = 0;
    col = 0;
}

static void scroll(void) {
    for (int y = 1; y < VGA_HEIGHT; y++) {
        for (int x = 0; x < VGA_WIDTH; x++) {
            vag[(y - 1) * VGA_WIDTH + x] = vag[y * VGA_WIDTH + x];
        }
    }
    for (int x = 0; x < VGA_WIDTH; x++) {
        vag[(VGA_HEIGHT - 1) * VGA_WIDTH + x] = make_cell(' ', color);
    }
    row = VGA_HEIGHT - 1;
}


static void new_Line(void){
    col = 0;
    row++;
    if(row == VGA_HEIGHT){
        scroll();
    }
    move_cusor();
}


void put_char(char c){
    if (c == '\n'){
        new_Line();
        return;
    }

    if(c == '\b'){
        vag[row * VGA_WIDTH + col - 1] = make_cell(' ', color);
        col--;
        move_cusor();
        return;
    }

    vag[row * VGA_WIDTH + col] = make_cell(c, color);
    col++;
    if(col == VGA_WIDTH){
        new_Line();
    }
    move_cusor();
}

#define KBD_BUF 64
static volatile char kbd_buf[KBD_BUF];
static volatile int kbd_head = 0;
static volatile int kbd_tail = 0;

static void kbd_push(char c){
    int next = (kbd_head + 1) % KBD_BUF;
    if (next == kbd_tail) return;
    kbd_buf[kbd_head] = c;
    kbd_head = next;
}

static int kbd_pop(char* c){
    if(kbd_tail == kbd_head) return 0;
    *c = kbd_buf[kbd_tail];
    kbd_tail = (kbd_tail + 1) % KBD_BUF;
    return 1;
}

void keyboard_handler(void){
    unsigned char sc = inb(0x60);
    if(sc == 0x2A || sc == 0x36) shift = 1;
    else if (sc == 0xAA || sc == 0xB6) shift = 0;
    else if (!(sc & 0x80)) {
        char c = shift ? scancode_map_shift[sc] : scancode_map[sc];
        if (c) kbd_push(c);
    }
    outb(0x20, 0x20);
}

extern void irq1_stub(void);
__asm__(
    ".global irq1_stub\n"
    "irq1_stub:\n"
    "    pusha\n"
    "    cld\n"
    "    call keyboard_handler\n"
    "    popa\n"
    "    iret\n"
);

extern void irq0_stub(void);
__asm__(
    ".global irq0_stub\n"
    "irq0_stub:\n"
    "    pusha\n"
    "    cld\n"
    "    call timer_handler\n"
    "    popa\n"
    "    iret\n"
);

static void pit_init(unsigned int hz) {
    unsigned int divisor = 1193182 / hz;
    outb(0x43, 0x36);
    outb(0x40, divisor & 0xFF);
    outb(0x40, (divisor >> 8) & 0xFF);
}

struct regs {
    unsigned int edi, esi, ebp, esp, ebx, edx, ecx, eax;
    unsigned int int_no, err_code;
    unsigned int eip, cs, eflags;
};

static const char* exception_names[32] = {
    "Divide Error", "Debug", "NMI", "Breakpoint",
    "Overflow", "Bound Range Exceeded", "Invalid Opcode", "Device Not Available",
    "Double Fault", "Coprocessor Segment Overrun", "Invalid TSS", "Segment Not Present",
    "Stack-Segment Fault", "General Protection Fault", "Page Fault", "Reserved",
    "x87 Floating-Point", "Alignment Check", "Machine Check", "SIMD Floating-Point",
    "Virtualization", "Control Protection", "Reserved", "Reserved",
    "Reserved", "Reserved", "Reserved", "Reserved",
    "Hypervisor Injection", "VMM Communication", "Security", "Reserved"
};

static unsigned int page_directory[1024] __attribute__((aligned(4096)));
static unsigned int first_page_table[1024] __attribute__((aligned(4096)));

void paging_init(void){
    for (int i = 0; i< 1024; i++){
        first_page_table[i] = (i * 4096) | 0x3;
    }
    for(int i = 0; i < 1024; i++){
        page_directory[i] = 0;
    }
    page_directory[0] = ((unsigned int)first_page_table) | 0x3;   // 맞는 코드

    __asm__ volatile ("mov %0, %%cr3" : : "r"(page_directory));

    unsigned int cr0;
    __asm__ volatile ("mov %%cr0, %0" : "=r"(cr0));
    cr0 |= 0x80000000;
    __asm__ volatile ("mov %0, %%cr0" : : "r"(cr0));
}

void print(const char* str);

static void print_hex(unsigned int n){
    const char* digits = "0123456789ABCDEF";
    print("0x");
    for(int i = 28; i>=0; i-=4){
        put_char(digits[(n>>i) & 0xF]);
    }
}
    
void exception_handler(struct regs* r){
    set_color(0x0F, 0x04);
    print("\n*** CPU EXCEPTION ***\n");
    print(exception_names[r->int_no]);
    print("\nint_no : "); print_hex(r->int_no);
    print("\nerr    : "); print_hex(r->err_code);
    print("\neip    : "); print_hex(r->eip);
    if (r->int_no == 14) {
        unsigned int cr2;
        __asm__ volatile ("mov %%cr2, %0" : "=r"(cr2));
        print("\ncr2    : "); print_hex(cr2);
    }
    print("\nSystem halted.");
}

extern unsigned int isr_table[32];


void idt_init(void) {
    pic_remap();
    for(int i = 0; i<32; i++){
        idt_set(i, isr_table[i]);
    }
    idt_set(0x20, (unsigned int)irq0_stub);
    idt_set(0x21, (unsigned int)irq1_stub);
    pit_init(100);
    ip.limit = sizeof(idt) - 1;
    ip.base  = (unsigned int)&idt;
    __asm__ volatile ("lidt %0" : : "m"(ip));
    __asm__ volatile ("sti");
}

static volatile unsigned int ticks = 0;
static unsigned int senconds = 0;

static void show_uptime(void){
    unsigned int s = senconds;
    int x = VGA_WIDTH - 1;
    do {
        vag[x] = make_cell('0' + (s % 10), 0x0E);
        s /= 10;
        x--;
    } while( s > 0 );
}

void timer_handler(void){
    ticks++;
    if (ticks % 100 == 0){
        senconds++;
        show_uptime();
    }
    outb(0x20, 0x20);
}

#define HEAP_SIZE (1024 * 1024)

struct block{
    unsigned int size;
    int free;
    struct block* next;
};

static unsigned char heap[HEAP_SIZE] __attribute__((aligned(16)));
static struct block* heap_head;

void heap_init(void){
    heap_head = (struct block*)heap;
    heap_head->size = HEAP_SIZE - sizeof(struct block);
    heap_head->free = 1;
    heap_head->next = 0;
}

void* kmalloc(unsigned int size){
    size = (size + 7) & ~7;
    struct block* cur = heap_head;
    while(cur){
        if (cur->free && cur->size >= size){
            if(cur->size >= size + sizeof(struct block) + 8){
                struct block* rest = (struct block*)((unsigned char*)(cur+1) + size);
                rest->size = cur->size - size - sizeof(struct block);
                rest->free = 1;
                rest->next = cur->next;
                cur->size = size;
                cur->next = rest;
            }
            cur->free = 0;
            return (void*)(cur + 1);
        }
        cur = cur->next;
    }
    return 0;
}

void kfree(void* pr){
    if(!pr) return;
    struct block* b = (struct block*)pr - 1;
    b->free = 1;
    struct block* cur = heap_head;
    while(cur && cur->next){
        if(cur->free && cur->next->free){
            cur->size += sizeof(struct block) + cur->next->size;
            cur->next = cur->next->next;
        } else{
            cur = cur->next;
        }
    }
}

static inline void outl(unsigned short port, unsigned int val){
    __asm__ volatile ("outl %0, %1" : : "a"(val), "Nd"(port));
}

static inline unsigned int inl(unsigned short port){
    unsigned int ret;
    __asm__ volatile ("inl %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

unsigned int pci_read(unsigned char bus, unsigned char slot, unsigned char func, unsigned char offset){
    unsigned int address = 0x80000000 | ((unsigned int)bus << 16) | ((unsigned int)slot << 11) | ((unsigned int)func << 8) | (offset & 0xFC);
    outl(0xCF8, address);
    return inl(0xCFC);
}

static void print_hexn(unsigned int n, int digits){
    const char* hex = "0123456789ABCDEF";
    for(int i = (digits - 1)* 4; i>=0; i-=4){
        put_char(hex[(n >> i) & 0xF]);
    }
}

void pci_scan(void){
    for (int bus = 0; bus < 256; bus++){
        for(int slot = 0; slot < 32; slot++){
            for(int fuc = 0; fuc < 8; fuc++){
                unsigned int id = pci_read(bus, slot, fuc, 0x00);
                unsigned short vendor = id & 0xFFFF;
                if(vendor == 0xFFFF) continue;
                unsigned short device = id >> 16;

                unsigned int class_reg = pci_read(bus, slot, fuc, 0x08);
                unsigned char class_code = class_reg >> 24;
                unsigned char subclass = (class_reg >> 16) & 0xFF;
                
                print_hexn(bus, 2); put_char(':');
                print_hexn(slot, 2); put_char('.');
                print_hexn(fuc, 1); print("  ");
                print_hexn(vendor, 4); put_char(':');
                print_hexn(device, 4); print("  class ");
                print_hexn(class_code, 2); put_char(':');
                print_hexn(subclass, 2);
                if (class_code == 0x02) print("  <- network");
                print("\n");
            }
        }
    }
}


void pci_write(unsigned char bus, unsigned char slot, unsigned char func, unsigned char offset, unsigned int val){
    unsigned int address = 0x80000000 | ((unsigned int)bus << 16) | ((unsigned int) slot << 11) | ((unsigned int) func << 8) | (offset & 0xFC);

    outl(0xCF8, address);
    outl(0xCFC, val);
}



int pci_find(unsigned short vendor, unsigned short device, unsigned char* out_bus, unsigned char* out_slot, unsigned char* out_func){
    for(int bus = 0; bus<256; bus++){
        for(int slot = 0; bus<32; slot++){
            for(int func = 0; func<8; func++){
                unsigned int id = pci_read(bus, slot, func, 0x00);
                if((id & 0xFFFF) == vendor && (id >> 16) == device){
                    *out_bus = bus;
                    *out_slot = slot;
                    *out_func = func;
                    return 1;
                }
            }
        }
    }
    return 0;
}

static unsigned int extra_tables[8][1024] __attribute__((aligned(4096)));
static int extra_used = 0;

void map_mmio(unsigned int phys, unsigned int size){
    for (unsigned int addr = phys & ~0xFFF; addr < phys + size; addr += 4096){
        unsigned int dir = addr >> 22;
        unsigned int idx = (addr >> 12) & 0x3FF;
        if (!(page_directory[dir] & 1)){
            if(extra_used == 8){ print("no page table left\n"); return; }
            unsigned int* t = extra_tables[extra_used++];
            for (int i = 0; i < 1024; i++) t[i] = 0;
            page_directory[dir] = (unsigned int)t | 0x3;
        }
        unsigned int* table = (unsigned int*)(page_directory[dir] & ~0xFFF);
        table[idx] = addr | 0x13;
    }
    __asm__ volatile ("mov %0, %%cr3" : : "r"(page_directory) : "memory");
}


static volatile unsigned int* e1000_mmio;
static unsigned char mac[6];

static unsigned int e1000_read(unsigned int reg){
    return e1000_mmio[reg/4];
}

static void e1000_write(unsigned int reg, unsigned int val){
    e1000_mmio[reg/4] = val;
}

#define NUM_RX 8
#define NUM_TX 8

struct rx_desc {
    unsigned int   addr_low;
    unsigned int   addr_high;
    unsigned short length;
    unsigned short checksum;
    unsigned char  status;
    unsigned char  errors;
    unsigned short special;
} __attribute__((packed));

struct tx_desc {
    unsigned int   addr_low;
    unsigned int   addr_high;
    unsigned short length;
    unsigned char  cso;
    unsigned char  cmd;
    unsigned char  status;
    unsigned char  css;
    unsigned short special;
} __attribute__((packed));

static struct rx_desc rx_descs[NUM_RX] __attribute__((aligned(128)));
static struct tx_desc tx_descs[NUM_TX] __attribute__((aligned(128)));
static unsigned char rx_bufs[NUM_RX][2048] __attribute__((aligned(16)));
static unsigned char tx_bufs[NUM_TX][2048] __attribute__((aligned(16)));
static int rx_cur = 0;
static int tx_cur = 0;

static void e1000_rx_init(void) {
    for(int i = 0; i < NUM_RX; i++){
        rx_descs[i].addr_low = (unsigned int)rx_bufs[i];
        rx_descs[i].addr_high = 0;
        rx_descs[i].status = 0;
    }
    e1000_write(0x2800, (unsigned int)rx_descs);
    e1000_write(0x2804, 0);
    e1000_write(0x2808, sizeof(rx_descs));
    e1000_write(0x2810, 0);
    e1000_write(0x2818, NUM_RX - 1);
    e1000_write(0x0100, (1 << 1) | (1 << 15) | (1 << 26));
}

static void e1000_tx_init(void) {
    for (int i = 0; i < NUM_TX; i++) {
        tx_descs[i].addr_low  = (unsigned int)tx_bufs[i];
        tx_descs[i].addr_high = 0;
        tx_descs[i].cmd       = 0;
        tx_descs[i].status    = 1;
    }
    e1000_write(0x3800, (unsigned int)tx_descs);
    e1000_write(0x3804, 0);
    e1000_write(0x3808, sizeof(tx_descs));
    e1000_write(0x3810, 0);
    e1000_write(0x3818, 0);
    e1000_write(0x0400, (1 << 1) | (1 << 3) | (0x0F << 4) | (0x40 << 12));
    e1000_write(0x0410, 0x0060200A);
}


void e1000_init(void){
    unsigned char bus, slot, func;
    if(!pci_find(0x8086, 0x100E, &bus, &slot, &func)){
        print("e1000 not found\n");
        return;
    }

    unsigned int bar0 = pci_read(bus, slot, func, 0x10) & ~0xF;

    unsigned int cmd = pci_read(bus, slot, func, 0x04);
    pci_write(bus, slot, func, 0x04, cmd | 0x6);

    map_mmio(bar0, 0x20000);
    e1000_mmio = (volatile unsigned int*)bar0;

    unsigned int ral = e1000_read(0x5400);
    unsigned int rah = e1000_read(0x5404);
    mac[0] = ral & 0xFF;
    mac[1] = (ral >> 8) & 0xFF;
    mac[2] = (ral >> 16) & 0xFF;
    mac[3] = (ral >> 24) & 0xFF;
    mac[4] = rah & 0xFF;
    mac[5] = (rah >> 8) & 0xFF;

    e1000_write(0x0000, e1000_read(0x0000) | (1 << 6));
    e1000_rx_init();
    e1000_tx_init();

    print("e1000 BAR0 = "); print_hex(bar0); print("\n");
    print("MAC = ");
    for (int i = 0; i< 6; i++){
        print_hexn(mac[i], 2);
        if(i<5) put_char(':');
    }
    print("\n");
}


void e1000_send(const unsigned char* data, unsigned short len){
    struct tx_desc* d = &tx_descs[tx_cur];
    while (!(d->status & 1)){   }
    for(int i = 0; i< len; i++){
        tx_bufs[tx_cur][i] = data[i];
    }
    d->length = len;
    d->cmd = (1<<0) | (1 << 1) | (1 << 3);
    d->status = 0;
    tx_cur = (tx_cur + 1) % NUM_TX;
    e1000_write(0x3818, tx_cur);
}

static unsigned char my_ip[4] = {0, 0, 0, 0};
static unsigned char gw_ip[4] = {0, 0, 0, 0};
static unsigned char gw_mac[6];
static int gw_known = 0;

static void print_dec(unsigned int n){
    char buf[10];
    int i = 0;
    if (n == 0) {
        put_char('0');
        return;
    }

    while(n > 0){
        buf[i++] = '0' + (n % 10);
        n /= 10;
    }
    while(i>0){
        put_char(buf[--i]);
    }
}

static void print_ip(const unsigned char* ip){
    for(int i = 0; i< 4; i++){
        print_dec(ip[i]);
        if(i<3) put_char('.');
    }
}

static int ip_equal(const unsigned char* a, const unsigned char* b){
    for(int i = 0; i<4; i++){
        if(a[i] != b[i]) return 0;
    }
    return 1;
}

static unsigned short checksum(const unsigned char* data, int len){
    unsigned int sum = 0;
    for(int i = 0; i+1<len; i+=2){
        sum += (data[i] << 8) | data[i + 1];
    }
    if(len & 1) sum += data[len - 1] << 8;
    while(sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    return ~sum & 0xFFFF;
}

static void eth_send(const unsigned char* dst_mac, unsigned short type, const unsigned char* payload, int len){
    unsigned char f[1514];
    for(int i = 0; i< 6; i++){
        f[i] = dst_mac[i];
    }
    for(int i = 0; i< 6; i++){
        f[6 + i] = mac[i];
    }
    f[12] = type >> 8;
    f[13] = type & 0xFF;
    for(int i = 0; i< len; i++){
        f[14 + i] = payload[i];
    }
    e1000_send(f, 14+len);
}

static void arp_send(unsigned short op, const unsigned char* dst_mac, const unsigned char* target_mac, const unsigned char* target_ip){
    unsigned char a[28];
    a[0] = 0x00; a[1] = 0x01;
    a[2] = 0x08; a[3] = 0x00;
    a[4] = 6;    a[5] = 4;
    a[6] = op >> 8; a[7] = op & 0xFF;
    for (int i = 0; i < 6; i++) a[8 + i]  = mac[i];
    for (int i = 0; i < 4; i++) a[14 + i] = my_ip[i];
    for (int i = 0; i < 6; i++) a[18 + i] = target_mac[i];
    for (int i = 0; i < 4; i++) a[24 + i] = target_ip[i];
    eth_send(dst_mac, 0x0806, a, 28);
}

static void handle_arp(const unsigned char* a){
    unsigned short op = (a[6] << 8) | a[7];
    const unsigned char* sender_mac = a + 8;
    const unsigned char* sender_ip = a + 14;
    const unsigned char* target_ip = a + 24;

    if(op == 1 && ip_equal(target_ip, my_ip)){
        arp_send(2, sender_mac, sender_mac, sender_ip);
        print("ARP: ");
        print_ip(sender_ip);
        print(" asked for us, replied\n");
    } else if(op == 2 && ip_equal(sender_ip, gw_ip)){
        for(int i = 0; i< 6; i++){
            gw_mac[i] = sender_mac[i];
        }
        gw_known = 1;
        print("ARP: gateway ");
        print_ip(sender_ip);
        print(" is ");
        for(int i = 0; i<6; i++){
            print_hexn(gw_mac[i], 2);
            if(i<5) put_char(':');
        }
        print("\n");
    }
}

static unsigned short ip_id = 0;

static void ip_send(const unsigned char* dst_mac, const unsigned char* dst_ip, unsigned char proto, const unsigned char* data, int len){
    unsigned char p[1500];
    int total = 20 + len;
    p[0] = 0x45;
    p[1] = 0;
    p[2] = total >> 8; p[3] = total & 0xFF;
    p[4] = ip_id >> 8; p[5] = ip_id & 0xFF;
    ip_id++;
    p[6] = 0x40; p[7] = 0;
    p[8] = 64;
    p[9] = proto;
    p[10] = 0; p[11] = 0;
    for (int i = 0; i < 4; i++) p[12 + i] = my_ip[i];
    for (int i = 0; i < 4; i++) p[16 + i] = dst_ip[i];
    unsigned short cs = checksum(p, 20);
    p[10] = cs >> 8; p[11] = cs & 0xFF;
    for (int i = 0; i < len; i++) p[20 + i] = data[i];
    eth_send(dst_mac, 0x0800, p, total);
}

static void handle_icmp(const unsigned char* src_mac, const unsigned char* src_ip, const unsigned char* icmp, int len){
    if(icmp[0] == 8){
        unsigned char r[1480];
        for(int i = 0; i< len; i++) r[i] = icmp[i];
        r[0] = 0;
        r[2] = 0;
        r[3] = 0;
        unsigned short cs = checksum(r, len);
        r[2] = cs >> 8;
        r[3] = cs & 0xFF;
        ip_send(src_mac, src_ip, 1, r, len);
        print("ICMP: ping from ");
        print_ip(src_ip);
        print(", reply sent\n");
    } else if(icmp[0] == 0){
        print("ICMP: pong from ");
        print_ip(src_ip);
        print(" seq ");
        print_dec((icmp[6] << 8) | icmp[7]);
        print("\n");
    }
}



static void udp_send(const unsigned char* dst_mac, const unsigned char* dst_ip, unsigned short src_port, unsigned short dst_port, const unsigned char* data, int len){
    unsigned char u[1480];
    int total = 8 + len;
    u[0] = src_port >> 8; u[1] = src_port & 0xFF;
    u[2] = dst_port >> 8; u[3] = dst_port & 0xFF;
    u[4] = total >> 8;    u[5] = total & 0xFF;
    u[6] = 0;             u[7] = 0;
    for (int i = 0; i < len; i++) u[8 + i] = data[i];
    ip_send(dst_mac, dst_ip, 17, u, total);
}

unsigned char u[300];
unsigned char c[4] = {0x37, 0x05, 0x00, 0xA0};
static int dhcp_state = 0;
unsigned char options[8] = {0x35, 0x1, 0x1, 0x37, 0x02, 0x01, 0x03, 0xff};
unsigned char options_request[5] = {0x35, 0x1, 0x3, 0x32, 0x04};

unsigned char dchp_server[4];
unsigned char offer_ip[4];

unsigned int dchp_state;

static void dchp_send(unsigned int type){   
    unsigned char bcast[6] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
    unsigned char bcast_ip[4] = {0xFF,0xFF,0xFF,0xFF};
    
    unsigned char magic_cookie[4] = {0x63, 0x82, 0x53, 0x63};
    
    
    u[0] = 1;
    u[1] = 1;
    u[2] = 6;
    for(int i = 0; i < 4; i++){
        u[i + 4] = c[i];
    }
    u[10] = 0x80;
    u[11] = 0x00;
    for(int i = 0; i<6; i++){
        u[28 + i] = mac[i];
    }

    for(int i = 0; i<4; i++){
        u[236+i] = magic_cookie[i];
    }
    if(type == 1){
        for(int i = 0; i<8; i++){
            u[240 + i] = options[i];
        }
    } else if(type == 3){
        for(int i = 0; i< 5; i++){
            u[240+i] = options_request[i];
        }
        for(int i = 0; i<4; i++){
            u[245+i] = offer_ip[i];
        }

        u[249] = 0x36;
        u[250] = 0x04;
        for(int i = 0; i<4; i++){
            u[251+i] = dchp_server[i];
        }

        u[255] = 0x37;
        u[256] = 0x2;
        u[257] = 0x1;
        u[258] = 0x3;
        u[259] = 0xFF;
    }
    udp_send(bcast, bcast_ip, 68, 67, u, 300);
}


static void dhcp_handle(const unsigned char* d, int len){
    if(d[0] != 2) return;
    for(int i = 0; i<4; i++){ 
        if(d[i + 4] != c[i]) return; //검증 
    }

    unsigned char type = 0;
    unsigned char router[4] = {0, 0, 0, 0}; // 뭐지 이게 내가 왜 만들었더라
    int o = 240; // 시작 부분
    while (o < len && d[o] != 0xFF) {
        if (d[o] == 0) { o++; continue; }
        unsigned char code = d[o]; // 코드
        unsigned char olen = d[o + 1]; //길이
        const unsigned char* v = d + o + 2; // 어.... 아마도... 상태 코드
        if (code == 53) type = v[0]; // ㅈ같은
        if (code == 54) for (int i = 0; i < 4; i++) dchp_server[i] = v[i]; // ip주소 담아둘껄?
        if (code == 3)  for (int i = 0; i < 4; i++) router[i] = v[i]; //이건 뭔지 진짜 모르겠다 왜 만들었었더라 이유가 있었는데
        o += 2 + olen;
    }

    if(type == 2 && dchp_state == 1){
        for(int i = 16; i<=19; i++){
            offer_ip[i-16] = d[i];
        }
        dchp_send(3);
        dchp_state = 2;
    } else if(type == 5 && dhcp_state == 2 ){ // offer인지 상태 검사
        for(int i = 16; i<=19; i++){
            my_ip[i-16] = d[i]; // 내 ip
        }
        for(int i = 0; i<4; i++){ //ACK일껄
            gw_ip[i] = router[i]; // 이건 또 뭐야
        }
        dchp_state = 3; //REQUEST 상태 전환
        unsigned char bcast[6] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF}; //브로드캐스트 ㅅㅂ 그놈의 브로드캐스트
        unsigned char zero[6] = {0,0,0,0,0,0}; // 이 새끼가 0추가한거
        arp_send(1, bcast, zero, gw_ip);
    }

}

static void handle_udp(const unsigned char* src_mac, const unsigned char* src_ip, const unsigned char* u, int len){
    unsigned short src_port = (u[0] << 8) | u[1];
    unsigned short dst_port = (u[2] << 8) | u[3];
    unsigned short ulen     = (u[4] << 8) | u[5];

    if(ulen<8 || ulen > len) return;
    const unsigned char* data = u + 8;
    int data_len = ulen - 8;

    if(dst_port == 68){
        dhcp_handle(data, data_len);
        return;
    }

    print("UDP: ");
    print_ip(src_ip);
    put_char(':');
    print_dec(src_port);

    print(" -> port ");
    print_dec(dst_port);
    print(" \"");
    for(int i = 0; i<data_len; i++){
        if(data[i] >= 32 && data[i] < 127){
            put_char(data[i]);
        }
    }
    print("\"\n");

    if(dst_port == 7){
        udp_send(src_mac, src_ip, dst_port, src_port, data, data_len);
    }   
    
}





#define TCP_FIN 0x01
#define TCP_SYN 0x02
#define TCP_RST 0x04
#define TCP_PSH 0x08
#define TCP_ACK 0x10


static unsigned short tcp_checksum(const unsigned char* src_ip, const unsigned char* det_ip, const unsigned char* seg, int len){
    unsigned char buf[12 + 1480];
    for(int i = 0; i<4; i++) buf[i] = src_ip[i];
    for(int i = 0; i<4; i++) buf[4 + i] = det_ip[i];

    buf[8] = 0;
    buf[9] = 6;
    buf[10] = len >> 8; buf[11] = len & 0xFF;
    for (int i = 0; i < len; i++) buf[12 + i] = seg[i];
    return checksum(buf, 12 + len);
}

static void put32(unsigned char* p, unsigned int v){
    p[0] = v >> 24;
    p[1] = v >> 16;
    p[2] = v >>8;
    p[3] = v;
}

static unsigned int get32(const unsigned char* p){
    return ((unsigned int)p[0] << 24) | (p[1] << 16) | (p[2] << 8) | p[3];
}


#define TCP_FREE        0
#define TCP_SYN_RCVD    1
#define TCP_ESTABLISHED 2
#define TCP_LAST_ACK    3
#define TCP_FIN_WAIT    4

#define MAX_CONN 8

struct tcp_conn {
    int            state;
    unsigned char  mac[6];
    unsigned char  ip[4];
    unsigned short port;
    unsigned int   my_seq;
    unsigned int   peer_seq;
};

static struct tcp_conn conns[MAX_CONN];
static unsigned short tcp_port = 80;

static struct tcp_conn* find_coon(const unsigned char* ip, unsigned short port){
    for(int i = 0; i< MAX_CONN; i++){
        if(conns[i].state != TCP_FREE && conns[i].port == port && ip_equal(conns[i].ip, ip)){
            return &conns[i];
        }
    }
    return 0;
}

static struct tcp_conn* alloc_conn(void){
    for(int i = 0; i<MAX_CONN; i++){
        if(conns[i].state == TCP_FREE) return &conns[i];
    }
    return 0;
}

static void tcp_send(struct tcp_conn* c, unsigned char flags, const unsigned char* data, int len){
    unsigned char t[1480];
    t[0] = tcp_port >> 8; t[1] = tcp_port & 0xFF;
    t[2] = c->port >> 8;  t[3] = c->port & 0xFF;
    put32(t + 4, c->my_seq);
    put32(t + 8, c->peer_seq);
    t[12] = 5 << 4;
    t[13] = flags;
    t[14] = 0x20; t[15] = 0x00;
    t[16] = 0; t[17] = 0;
    t[18] = 0; t[19] = 0;
    for (int i = 0; i < len; i++) t[20 + i] = data[i];
    unsigned short cs = tcp_checksum(my_ip, c->ip, t, 20 + len);
    t[16] = cs >> 8; t[17] = cs & 0xFF;
    ip_send(c->mac, c->ip, 6, t, 20 + len);

    c->my_seq += len;
    if (flags & (TCP_SYN | TCP_FIN)) c->my_seq += 1;
}

static void append_str(char* buf, int* pos, const char* s){
    for(int i = 0; s[i]; i++) buf[(*pos)++] = s[i];
}

static void append_dec(char* buf, int* pos, unsigned int n){
    char tmp[10];
    int i = 0;
    if(n == 0) {
        buf[(*pos)++] = '0'; 
        return;
    }
    while(n > 0){
        tmp[i++] = '0' + (n % 10);
        n /= 10;
    }
    while(i > 0){
        buf[(*pos)++] = tmp[--i];
    }
}

static unsigned int http_count = 0;

static void http_handle(struct tcp_conn* c, const unsigned char* req, int len){
    char path[64];
    int p = 0;
    if(len < 5 || req[0] != 'G' || req[1] != 'E' || req[2] != 'T' || req[3] != ' ') return;
    for(int i = 4; i < len && req[i] != ' ' && p < 63; i++){
        path[p++] = req[i];
    }
    path[p] = 0;    

    print("HTTP: GET");
    print(path);
    print("\n");

    char body[512];
    int b = 0;
    const char* status;
    if(path[0] == '/' && path[1] == 0){
        http_count++;
        status = "200 OK";
        append_str(body, &b, "<html><body><h1>Hello from customOs!</h1><p>uptime: ");

        append_dec(body, &b, ticks/100);
        append_str(body, &b, " s</p><p>request #");
        append_dec(body, &b, http_count);
        append_str(body, &b, "</p></body></html>");
    } else {
        status = "404 Not Found";
        append_str(body, &b, "<h1>404 Not Found</h1>");
    }

    char resp[1024];
    int r = 0;
    append_str(resp, &r, "HTTP/1.1 ");
    append_str(resp, &r, status);
    append_str(resp, &r, "\r\nContent-Type: text/html\r\nContent-Length: ");
    append_dec(resp, &r, b);
    append_str(resp, &r, "\r\nConnection: close\r\n\r\n");
    for (int i = 0; i < b; i++) resp[r++] = body[i];

    tcp_send(c, TCP_ACK | TCP_PSH, (const unsigned char*)resp, r);
    tcp_send(c, TCP_FIN | TCP_ACK, 0, 0);
    c->state = TCP_FIN_WAIT;
}

static void handle_tcp(const unsigned char* src_mac, const unsigned char* src_ip, const unsigned char* t, int len){ //e1000_poll → net_handle → handle_ipv4 → handle_tcp 실행 순서
    unsigned short src_port = (t[0] << 8) | t[1];
    unsigned short dst_port = (t[2] << 8) | t[3];
    unsigned int   seq      = get32(t + 4);
    int            off      = (t[12] >> 4) * 4;
    unsigned char  flags    = t[13];
    const unsigned char* data = t + off;
    int data_len = len - off;

    if(dst_port != tcp_port) return;

    struct tcp_conn* c = find_coon(src_ip, src_port);

    if(flags & TCP_SYN){
        if(!c) c = alloc_conn();
        if(!c) return;
        for(int i = 0; i< 6; i++) c->mac[i] = src_mac[i];
        for(int i = 0; i<4; i++) c->ip[i] = src_ip[i];
        c->port     = src_port;
        c->peer_seq = seq + 1;
        c->my_seq   = 1000;
        tcp_send(c, TCP_SYN | TCP_ACK, 0, 0);
        c->state = TCP_SYN_RCVD;
        return;
    }

    if (!c) return;

    if(c->state == TCP_SYN_RCVD && (flags & TCP_ACK)){
        c->state = TCP_ESTABLISHED;
    }

    if(c->state == TCP_ESTABLISHED && data_len >0){
        if(seq== c->peer_seq){
            c->peer_seq += data_len;
            http_handle(c, data, data_len);
            if(c->state == TCP_ESTABLISHED) tcp_send(c, TCP_ACK, 0,0);
        } else{
            tcp_send(c, TCP_ACK, 0, 0);
        }
    }

    if(flags & TCP_FIN){
        if(c->state == TCP_ESTABLISHED){
            c->peer_seq += 1;
            tcp_send(c, TCP_FIN | TCP_ACK, 0,0);
            c->state = TCP_LAST_ACK;
        } else if(c->state == TCP_LAST_ACK){
            c->peer_seq = seq + data_len + 1;
            tcp_send(c, TCP_ACK, 0,0);
            c->state = TCP_FREE;
        }
        return;
    }
    
    if(c->state == TCP_LAST_ACK && (flags & TCP_ACK)){
        c->state = TCP_FREE;
    }
}


static void handle_ipv4(const unsigned char* src_mac, const unsigned char* p, int len){
    if((p[0] >> 4) != 4) return;
    int hil = (p[0] & 0x0F) * 4;
    int total = (p[2] << 8) | p[3];
    if(total > len) return;
    unsigned char bcast[6] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
    if(!ip_equal(p+16, my_ip) && !ip_equal(p+16, bcast)) return;
    if (p[9] == 1) handle_icmp(src_mac, p + 12, p + hil, total - hil);
    else if (p[9] == 17) handle_udp(src_mac, p + 12, p + hil, total - hil);
    else if (p[9] == 6) handle_tcp(src_mac, p + 12, p+hil, total - hil);
}

static void net_handle(const unsigned char* f, int len){
    unsigned short type = (f[12] << 8) | f[13];
    if(type == 0x0806) handle_arp(f+14);
    else if(type == 0x0800) handle_ipv4(f + 6, f + 14, len - 14);
}

void e1000_poll(void) {
    while (rx_descs[rx_cur].status & 1) {
        net_handle(rx_bufs[rx_cur], rx_descs[rx_cur].length);
        rx_descs[rx_cur].status = 0;
        int old = rx_cur;
        rx_cur = (rx_cur + 1) % NUM_RX;
        e1000_write(0x2818, old);
    }
}


static unsigned short ping_seq = 0;

void ping(const unsigned char* dst_ip){
    unsigned char m[16];
    m[0] = 8; m[1] = 0;
    m[2] = 0; m[3] = 0;
    m[4] = 0x12; m[5] = 0x34;
    m[6] = ping_seq >> 8; m[7] = ping_seq & 0xFF;
    ping_seq++;
    for (int i = 8; i < 16; i++) m[i] = 'a' + i;
    unsigned short cs = checksum(m, 16);
    m[2] = cs >> 8; m[3] = cs & 0xFF;
    ip_send(gw_mac, dst_ip, 1, m, 16);
    print("ICMP: ping sent to "); print_ip(dst_ip); print("\n");
}

void print(const char* str) {
    for (int i = 0; str[i] != '\0'; i++) {
        put_char(str[i]);
    }
}

#define SHELL_MAX 64
static char line[SHELL_MAX];
static int line_len = 0;

static int str_eq(const char* a, const char* b){
    while(*a && *a == *b) {a++; b++;}
    return *a==*b;
}

static int starts_with(const char* s, const char* prefix){
    while(*prefix){
        if(*s != *prefix) return 0;
        s++; prefix++;
    }
    return 1;
}

static int parse_ip(const char* s, unsigned char* out) {
    for (int i = 0; i < 4; i++) {
        int n = 0, digits = 0;
        while (*s >= '0' && *s <= '9') {
            n = n * 10 + (*s - '0');
            s++; digits++;
        }
        if (digits == 0 || n > 255) return 0;
        out[i] = n;
        if (i < 3) {
            if (*s != '.') return 0;
            s++;
        }
    }
    return *s == '\0';
}

static void cmd_conns(void) {
    int count = 0;
    for (int i = 0; i < MAX_CONN; i++) {
        if (conns[i].state == TCP_FREE) continue;
        print_ip(conns[i].ip); put_char(':'); print_dec(conns[i].port);
        print(" state "); print_dec(conns[i].state); print("\n");
        count++;
    }
    if (count == 0) print("no connections\n");
}

static void shell_exec(void) {
    line[line_len] = '\0';
    if (line_len == 0) {
    } else if (str_eq(line, "help")) {
        print("help clear uptime ip ping <ip> conns\n");
    } else if (str_eq(line, "clear")) {
        clear_screen();
    } else if (str_eq(line, "uptime")) {
        print_dec(ticks / 100); print(" s\n");
    } else if (str_eq(line, "ip")) {
        print("ip "); print_ip(my_ip);
        print("  gw "); print_ip(gw_ip);
        print(gw_known ? " (MAC known)\n" : " (MAC unknown)\n");
    } else if (starts_with(line, "ping ")) {
        unsigned char target[4];
        if (!parse_ip(line + 5, target)) print("usage: ping a.b.c.d\n");
        else if (!gw_known) print("gateway MAC unknown\n");
        else ping(target);
    } else if (str_eq(line, "conns")) {
        cmd_conns();
    } else {
        print("unknown command: "); print(line); print("\n");
    }
    line_len = 0;
    print("> ");
}

static void shell_input(char c){
    if(c == '\n'){
        put_char('\n');
        shell_exec();
    } else if(c == '\b'){
        if(line_len > 0){
            line_len--;
            put_char('\b');
        }
    } else if( c >= ' ' && line_len < SHELL_MAX - 1){
        line[line_len++] = c;
        put_char(c);
    }
}


void kernel_main(void) {
    gdt_init();
    idt_init();
    paging_init();
    heap_init();
    clear_screen();
    print("Hello OS\n");

    set_color(0x0A, 0x00);
    print("green text\n");

    set_color(0x0F, 0x01);
    print("white on blue\n");
    print("hello world!");

    set_color(0x0F, 0x00);

    print("\n");
    pci_scan();
    e1000_init();
    dchp_send(1);
    dchp_state = 1;

    print("> ");
    while (1) {
        __asm__ volatile ("hlt");
        e1000_poll();
        char c;
        while (kbd_pop(&c)) shell_input(c);
    }
}   
