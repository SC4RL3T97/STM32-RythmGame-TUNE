#include "oled_ssd1306.h"
#include "board_config.h"

int oled_init(OledBus *bus) {
    static const uint8_t data[]={0x00,0xae,0xd5,0x80,0xa8,0x3f,0xd3,0x00,0x40,
        0x8d,0x14,0x20,0x00,0xa1,0xc8,0xda,0x12,0x81,0x7f,0xd9,0xf1,0xdb,0x40,0xa4,0xa6,0xae};
    if (!bus || !bus->write) return -1;
    return bus->write(bus->ctx,bus->address,data,sizeof(data));
}

int oled_contrast(OledBus *bus,uint8_t level) {
    const uint8_t data[]={0x00,0x81,level};
    return (!bus || !bus->write) ? -1 : bus->write(bus->ctx,bus->address,data,sizeof(data));
}
int oled_visible(OledBus *bus,int visible) {
    const uint8_t data[]={0x00,visible ? 0xafu : 0xaeu};
    return (!bus || !bus->write) ? -1 : bus->write(bus->ctx,bus->address,data,sizeof(data));
}

int oled_page(OledBus *bus,unsigned page,const uint8_t pixels[OLED_COLUMNS]) {
    if (!bus || !bus->write || !pixels || page>=OLED_PAGES) return -1;
    const uint8_t cursor[]={0x00,0x21,0,OLED_COLUMNS-1,0x22,(uint8_t)page,(uint8_t)page};
    if (bus->write(bus->ctx,bus->address,cursor,sizeof(cursor))) return -1;
    uint8_t packet[OLED_COLUMNS+1];
    packet[0]=0x40;
    for (unsigned i=0;i<OLED_COLUMNS;i++) packet[i+1]=pixels[i];
    return bus->write(bus->ctx,bus->address,packet,sizeof(packet));
}
