#include <Arduino.h>
#include <SparkFun_u-blox_GNSS_Arduino_Library.h>
#include <_Adafruit_ST7789.h>
extern "C" {
#include <radio.h>
#include <nrf_soc.h>
#include <udrv_dfu.h>
#include <nrf_crypto_rng.h>
}
#include "mesh_port.h"
#include "ui.h"
#include "device.h"

void setup() {
    field::startDevice();
}
void loop() {
    field::pollDevice();
}
