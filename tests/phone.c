// Fake SoftDevice events to exercise the exact receive and send guards.
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
enum {
    NRF_SUCCESS,
    NRF_ERROR_BUSY,
    NRF_ERROR_RESOURCES,
    NRF_ERROR_INVALID_STATE,
    BLE_GAP_EVT_CONNECTED,
    BLE_GAP_EVT_DISCONNECTED,
    BLE_GAP_EVT_PASSKEY_DISPLAY,
    BLE_NUS_EVT_RX_DATA,
    BLE_CONN_HANDLE_INVALID = 65535
};
typedef struct {
    int sm, lv;
} ble_gap_conn_sec_mode_t;
typedef struct {
    ble_gap_conn_sec_mode_t sec_mode;
    int encr_key_size;
} ble_gap_conn_sec_t;
typedef struct {
    int type, conn_handle;
    struct {
        struct {
            uint16_t length;
            uint8_t *p_data;
        } rx_data;
    } params;
} ble_nus_evt_t;
typedef struct {
    int conn_handle;
    struct {
        struct {
            char passkey[7];
        } passkey_display;
    } params;
} ble_gap_evt_t;
typedef struct {
    struct {
        int evt_id;
    } header;
    struct {
        ble_gap_evt_t gap_evt;
    } evt;
} ble_evt_t;
static struct {
    int type;
} m_adv_uuids[1];
static struct {
    int uuid_type;
} m_nus;
static int uhal_is_advertising, m_ble_nus_max_data_len, rejected, mock_result;
static ble_gap_conn_sec_t mock;
#define __DMB() ((void)0)
#define sd_ble_gap_conn_sec_get(h, p) (*(p) = mock, NRF_SUCCESS)
#define sd_ble_gap_disconnect(...) (++rejected)
#define sd_ble_gap_device_name_set(...) NRF_SUCCESS
#define BLE_GAP_CONN_SEC_MODE_SET_NO_ACCESS(p) ((void)(p))
#define ble_advertising_advdata_update(...) NRF_SUCCESS
#define uhal_advertising_start(t) ((uhal_is_advertising = (t)), 0)
#define uhal_stop_ble() (uhal_is_advertising = 0)
#define ble_nus_data_send(...) mock_result
typedef struct {
    struct {
        struct {
            uint8_t *p_passkey;
        } passkey;
    } gap_opt;
} ble_opt_t;
static uint8_t *fixed;
#define sd_ble_opt_set(k, p) (fixed = (p)->gap_opt.passkey.p_passkey, NRF_SUCCESS)
#include "phone_transport.h"
int main(void) {
    uint8_t msg[177] = {22, 7}, buf[176] = {0};
    char pin[7];
    ble_evt_t e = {{BLE_GAP_EVT_CONNECTED}, {{12, {{"031415"}}}}};
    ble_nus_evt_t rx = {BLE_NUS_EVT_RX_DATA, 12, {{2, msg}}};
    field_evt(&e);
    assert(rejected == 1 && !field_phone_state(pin));
    assert(!field_phone_pin(123) && field_phone_pin(123456) && !memcmp(fixed, "123456", 6));
    assert(field_phone_pin(0) && !fixed);
    assert(field_phone_open("MeshCore-Field") && uhal_is_advertising == 120);
    assert(field_phone_state(pin) == 1 && !field_phone_open("MeshCore-Field"));
    field_evt(&e);
    e.header.evt_id = BLE_GAP_EVT_PASSKEY_DISPLAY;
    field_evt(&e);
    assert(field_phone_state(pin) == 2 && !strcmp(pin, "031415"));
    mock = (ble_gap_conn_sec_t){{1, 2}, 16};
    field_nus(&rx);
    assert(!field_in && field_phone_send(msg, 2) < 0);
    mock.sec_mode.lv = 3;
    mock.encr_key_size = 12;
    field_nus(&rx);
    assert(!field_in && field_phone_state(pin) == 2);
    mock.encr_key_size = 16;
    assert(field_phone_state(pin) == 3 && !pin[0]);
    m_ble_nus_max_data_len = 182;
    assert(field_phone_state(pin) == 4);
    rx.conn_handle = 11;
    field_nus(&rx);
    assert(!field_in);
    rx.conn_handle = 12;
    for (int i = 0; i < 14; i++) {
        field_nus(&rx);
        assert(field_phone_read(buf) == 2 && !memcmp(buf, msg, 2) && !field_phone_read(buf));
    }
    mock_result = NRF_ERROR_BUSY;
    assert(!field_phone_send(msg, 2));
    mock_result = NRF_SUCCESS;
    assert(field_phone_send(msg, 2) == 1);
    for (int i = 0; i < 5; i++)
        field_nus(&rx);
    assert(field_phone_state(pin) < 0);
    e.header.evt_id = BLE_GAP_EVT_DISCONNECTED;
    field_evt(&e);
    assert(!field_phone_state(pin) && !field_phone_read(buf));
    field_phone_close();
    assert(field_phone_open("MeshCore-Field"));
    e.header.evt_id = BLE_GAP_EVT_CONNECTED;
    field_evt(&e);
    rx.params.rx_data.length = 177;
    field_nus(&rx);
    assert(field_phone_state(pin) < 0 && !field_phone_read(buf));
    field_phone_close();
    puts("BLE opt-in, PIN, encryption, MTU, connection isolation and queue limits passed");
}
