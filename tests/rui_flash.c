// Run the patched RUI3 flash module against a one-page fake nRF flash backend.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "udrv_flash.h"

enum { UDRV_RETURN_OK, UDRV_BUFF_OVERFLOW, UDRV_INTERNAL_ERR,
       UDRV_ADDR_NOT_ALIGNED, UDRV_LEN_NOT_ALIGNED };
static uint8_t memory[4096];
static unsigned erases, writes;
static bool fail;
static void uhal_flash_init(void) {}
static void uhal_flash_deinit(void) {}
static uint32_t uhal_flash_get_page_size(void) { return sizeof memory; }
static bool uhal_flash_check_addr_valid(uint32_t addr, uint32_t n) {
    return n <= sizeof memory && addr <= sizeof memory - n;
}
static int32_t uhal_flash_read(uint32_t addr, uint8_t *out, uint32_t n) {
    assert(uhal_flash_check_addr_valid(addr, n));
    if (fail)
        return -UDRV_INTERNAL_ERR;
    memcpy(out, memory + addr, n);
    return UDRV_RETURN_OK;
}
static int32_t uhal_flash_erase(uint32_t addr, uint32_t n) {
    assert(addr == 0 && n == sizeof memory);
    ++erases;
    memset(memory, 255, n);
    return UDRV_RETURN_OK;
}
static int32_t uhal_flash_write(uint32_t addr, uint8_t *in, uint32_t n) {
    assert(addr == 0 && n == sizeof memory);
    ++writes;
    memcpy(memory, in, n);
    return UDRV_RETURN_OK;
}

#include "udrv_flash.c"

int main(void) {
    uint8_t sample[28] = {1, 2, 3};
    uint8_t result[28] = {0};
    memory[99] = 123;
    udrv_flash_init();
    assert(udrv_flash_write(0, sizeof sample, sample) == UDRV_RETURN_OK);
    assert(writes == 1 && erases == 1 && memory[99] == 123);
    assert(udrv_flash_write(0, sizeof sample, sample) == UDRV_RETURN_OK);
    fail = true;
    assert(udrv_flash_read(0, sizeof result, result) == -UDRV_INTERNAL_ERR);
    assert(result[0] == 0);
    sample[0] = 77;
    assert(udrv_flash_write(0, sizeof sample, sample) == -UDRV_INTERNAL_ERR);
    assert(writes == 1 && erases == 1 && memory[0] == 1);
    fail = false;
    assert(udrv_flash_read(0, sizeof result, result) == UDRV_RETURN_OK);
    assert(result[0] == 1);
    puts("RUI3 read errors prevented stale reads and flash erase");
}
