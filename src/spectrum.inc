#include "../generated/spectrum.inc"
_Static_assert(RG_SAMPLE_RATE==16000 && sizeof spec_index/sizeof *spec_index==GAME_TRACK_COUNT+1,"Regenerate spectrum");
static uint32_t spectrum_at(unsigned track,uint32_t sample){
    if(track>=GAME_TRACK_COUNT)return 0;
    unsigned i=spec_index[track]+sample/(RG_SAMPLE_RATE/8u);
    return i<spec_index[track+1]?spec_data[i]:0;
}
/* SSD1306 horizontal addressing. Two pages in one transaction. */
static int spectrum_send(OledBus *bus,uint8_t *sent,uint32_t bars){
    const uint8_t cursor[]={0,0x21,32,95,0x22,6,7};
    uint8_t packet[129]={0x40};
    unsigned changed=0;
    for(unsigned i=0;i<8;i++,bars>>=4){
        unsigned h=bars&15u;
        unsigned mask=(0xffffu<<(16u-h))&0xffffu;
        for(unsigned j=1;j<=6;j++){
            packet[1+i*8+j]=(uint8_t)mask;
            packet[65+i*8+j]=(uint8_t)(mask>>8);
        }
    }
    for(unsigned i=0;i<128;i++)
        changed|=sent[800+i+(i>=64?64:0)]^packet[1+i];
    if(!changed)return 0;
    if(bus->write(bus->ctx,bus->address,cursor,sizeof cursor) ||
       bus->write(bus->ctx,bus->address,packet,sizeof packet))return -1;
    for(unsigned i=0;i<128;i++)sent[800+i+(i>=64?64:0)]=packet[1+i];
    return 0;
}
