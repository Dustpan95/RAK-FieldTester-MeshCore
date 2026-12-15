#pragma once
// Compiled in RUI's uhal_ble.c. One GATT write is one command, never an AT line.
// There is one peripheral link. Only its event handler produces receive frames.
static volatile uint8_t field_enabled, field_in, field_out, field_overflow;
static volatile uint16_t field_link = BLE_CONN_HANDLE_INVALID;
static volatile char field_code[6];
static struct {
    uint8_t len, bytes[176];
} field_input[5];

static bool field_secure(void) {
    ble_gap_conn_sec_t sec;
    return field_enabled && field_link != BLE_CONN_HANDLE_INVALID &&
           sd_ble_gap_conn_sec_get(field_link, &sec) == NRF_SUCCESS && sec.sec_mode.sm == 1 &&
           sec.sec_mode.lv >= 3 && sec.encr_key_size == 16;
}
static void field_nus(ble_nus_evt_t *e) {
    if (e->type != BLE_NUS_EVT_RX_DATA || e->conn_handle != field_link || !field_secure())
        return;
    uint16_t len = e->params.rx_data.length;
    uint8_t index = field_in, next = (index + 1) % 5;
    if (!len || len > 176 || next == field_out) {
        field_overflow = 1;
        return;
    }
    memcpy(field_input[index].bytes, e->params.rx_data.p_data, len);
    field_input[index].len = len;
    __DMB();
    field_in = next;
}
static void field_evt(ble_evt_t const *evt) {
    const ble_gap_evt_t *gap = &evt->evt.gap_evt;
    switch (evt->header.evt_id) {
    case BLE_GAP_EVT_CONNECTED:
        if (!field_enabled) {
            sd_ble_gap_disconnect(gap->conn_handle, BLE_HCI_REMOTE_USER_TERMINATED_CONNECTION);
            return;
        }
        field_link = gap->conn_handle;
        m_ble_nus_max_data_len = 20;
        break;
    case BLE_GAP_EVT_DISCONNECTED:
        field_enabled = 0;
        field_link = BLE_CONN_HANDLE_INVALID;
        for (unsigned i = 0; i < 6; i++)
            field_code[i] = 0;
        break;
    case BLE_GAP_EVT_PASSKEY_DISPLAY:
        if (field_enabled && gap->conn_handle == field_link)
            for (unsigned i = 0; i < 6; i++)
                field_code[i] = gap->params.passkey_display.passkey[i];
        break;
    }
}
int field_phone_pin(uint32_t pin) {
    static uint8_t digits[6];
    if (field_enabled || field_link != BLE_CONN_HANDLE_INVALID ||
        (pin && (pin < 100000 || pin > 999999)))
        return 0;
    ble_opt_t opt = {0};
    if (pin) {
        for (int i = 5; i >= 0; i--) {
            digits[i] = '0' + pin % 10;
            pin /= 10;
        }
        opt.gap_opt.passkey.p_passkey = digits;
    }
    return sd_ble_opt_set(BLE_GAP_OPT_PASSKEY, &opt) == NRF_SUCCESS;
}
int field_phone_open(const char *name) {
    if (field_link != BLE_CONN_HANDLE_INVALID || field_enabled || strlen(name) > 24)
        return 0;
    field_in = field_out = field_overflow = 0;
    m_adv_uuids[0].type = m_nus.uuid_type;
    ble_gap_conn_sec_mode_t perm;
    BLE_GAP_CONN_SEC_MODE_SET_NO_ACCESS(&perm);
    if (sd_ble_gap_device_name_set(&perm, (const uint8_t *)name, strlen(name)) != NRF_SUCCESS ||
        ble_advertising_advdata_update(&m_advertising, &init.advdata, &init.srdata) != NRF_SUCCESS)
        return 0;
    field_enabled = 1;
    if (uhal_advertising_start(120) != 0) {
        field_enabled = 0;
        return 0;
    }
    return 1;
}
void field_phone_close(void) {
    field_enabled = 0;
    if (field_link != BLE_CONN_HANDLE_INVALID || uhal_is_advertising)
        uhal_stop_ble();
    for (unsigned i = 0; i < 6; i++)
        field_code[i] = 0;
    memset(field_input, 0, sizeof field_input);
}
int field_phone_state(char *pin) {
    pin[0] = 0;
    if (!field_enabled)
        return 0;
    if (field_link == BLE_CONN_HANDLE_INVALID)
        return 1;
    if (field_overflow)
        return -1;
    if (!field_secure()) {
        for (unsigned i = 0; i < 6; i++)
            pin[i] = field_code[i];
        pin[6] = 0;
        return 2;
    }
    return m_ble_nus_max_data_len >= 176 ? 4 : 3;
}
int field_phone_read(uint8_t *data) {
    uint8_t i = field_out;
    if (i == field_in || !field_secure())
        return 0;
    __DMB();
    int n = field_input[i].len;
    memcpy(data, field_input[i].bytes, n);
    memset(&field_input[i], 0, sizeof field_input[i]);
    __DMB();
    field_out = (i + 1) % 5;
    return n;
}
int field_phone_send(uint8_t *data, uint16_t n) {
    if (!field_secure() || !n || n > 176 || n > m_ble_nus_max_data_len)
        return -1;
    uint16_t len = n;
    uint32_t result = ble_nus_data_send(&m_nus, data, &len, field_link);
    if (result == NRF_ERROR_RESOURCES || result == NRF_ERROR_BUSY || result == NRF_ERROR_INVALID_STATE)
        return 0;
    return result == NRF_SUCCESS && len == n ? 1 : -1;
}
