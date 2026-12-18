#include "save_store.h"

/* RM0368: the catalog build reserves sectors 1 and 2; legacy builds use 6 and 7. */
#define FLASH_SAVE_START 0x08004000u
#define FLASH_SAVE_BANK_BYTES (16u * 1024u)
#define FLASH_SAVE_SECTOR 1u
#define FLASH_REG(offset) (*(volatile uint32_t *)(0x40023c00u + (offset)))
#define FLASH_ACR FLASH_REG(0x00u)
#define FLASH_KEYR FLASH_REG(0x04u)
#define FLASH_SR FLASH_REG(0x0cu)
#define FLASH_CR FLASH_REG(0x10u)
#define FLASH_LOCK (1u << 31)
#define FLASH_BUSY (1u << 16)
#define FLASH_ERRORS 0xf2u
#define FLASH_PROGRAM_WORD (2u << 8)
#define FLASH_DATA_CACHE (1u << 10)
#define FLASH_RESET_DATA_CACHE (1u << 12)

static volatile uint32_t *save_word(unsigned bank,unsigned word) {
    return (volatile uint32_t *)(uintptr_t)(FLASH_SAVE_START+bank*FLASH_SAVE_BANK_BYTES+word*4u);
}

static uint32_t flash_read(unsigned bank,unsigned word) {
    return *save_word(bank,word);
}

static int flash_begin(void) {
    while (FLASH_SR&FLASH_BUSY) {}
    if (FLASH_CR&FLASH_LOCK) {
        FLASH_KEYR=0x45670123u;
        FLASH_KEYR=0xcdef89abu;
        if (FLASH_CR&FLASH_LOCK) return -1;
    }
    FLASH_SR=FLASH_ERRORS|1u;
    return 0;
}

static int flash_finish(void) {
    while (FLASH_SR&FLASH_BUSY) {}
    unsigned errors=FLASH_SR&FLASH_ERRORS;
    FLASH_CR=FLASH_LOCK;
    FLASH_SR=FLASH_ERRORS|1u;
    uint32_t acr=FLASH_ACR;
    if (acr&FLASH_DATA_CACHE) {
        FLASH_ACR=acr&~FLASH_DATA_CACHE;
        FLASH_ACR=(acr&~FLASH_DATA_CACHE)|FLASH_RESET_DATA_CACHE;
        FLASH_ACR=acr&~FLASH_DATA_CACHE;
        FLASH_ACR=acr;
    }
    return errors ? -1 : 0;
}

static int flash_program(unsigned bank,unsigned word,uint32_t value) {
    if (value==UINT32_MAX) return 0;
    if (flash_begin()) return -1;
    FLASH_CR=FLASH_PROGRAM_WORD|1u;
    *save_word(bank,word)=value;
    int result=flash_finish();
    return result || flash_read(bank,word)!=value ? -1 : 0;
}

static int flash_erase(unsigned bank) {
    if (flash_begin()) return -1;
    FLASH_CR=FLASH_PROGRAM_WORD|((FLASH_SAVE_SECTOR+bank)<<3)|(1u<<1);
    FLASH_CR|=1u<<16;
    return flash_finish();
}

const SaveFlash board_save_flash={FLASH_SAVE_BANK_BYTES/(4u*SAVE_RECORD_WORDS),
                                 flash_read,flash_program,flash_erase};
