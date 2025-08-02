/* network.c
 *
 * Copyright (C) 2025 Jon Brogdon <jlbrogdon@gmail.com>
 *
 * This file is part of ESP Multi-login SSH Server
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at:
 *
 * https://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include "sdkconfig.h"
/* include ssh_server_config.h first  */
#include "network.h"
#include "my_config.h"
#include "ssh_server_config.h"
#include "time_helper.h"

/* wolfSSL */
#ifndef WOLFSSL_USER_SETTINGS
    #error "WOLFSSL_USER_SETTINGS should have been defined in project cmake"
#endif
/* Important: make sure settings.h appears before any other wolfSSL headers */
#include <wolfssl/wolfcrypt/settings.h>
#include <wolfssl/wolfcrypt/port/Espressif/esp32-crypt.h>
#include <wolfssl/wolfcrypt/logging.h>
#ifndef WOLFSSL_ESPIDF
    #error "Problem with wolfSSL user_settings."
    #error "Check [project]/components/wolfssl/include"
#endif
#ifdef WOLFSSL_STALE_EXAMPLE
    #warning "This project is configured using local, stale wolfSSL code. See Makefile."
#endif

#define LOG_LOCAL_LEVEL ESP_LOG_INFO
#include <esp_log.h>

static const char* TAG = "Network";

/* See ssh_server_config.h for optional physical ethernet: USE_ENC28J60 */
#ifdef USE_ENC28J60
    #include <enc28j60_helper.h>
#elif defined(CONFIG_EXAMPLE_USE_OPENETH)
    #include "openeth_connect.h"
#else
    #include "wifi_connect.h"
#endif

/*
 * there may be any one of multiple ethernet interfaces
 * do we have one or not?
 **/
static bool NoEthernet()
{
    bool ret = true;
#ifdef USE_ENC28J60
    /* the ENC28J60 is only available if one has been installed  */
    if (EthernetReady_ENC28J60()) {
        ret = false;
    }
#elif defined(CONFIG_EXAMPLE_USE_OPENETH)
    if (openeth_ready()) {
      ret = false;
    }
#else
    /* WiFi is pretty much always available on the ESP32 */
    if (wifi_ready()) {
        ret = false;
    }
#endif

    return ret;
}

#if defined(WOLFSSH_SERVER_IS_AP) || defined(WOLFSSH_SERVER_IS_STA)
void init_nvsflash()
{
    esp_err_t ret = ESP_OK;
    ESP_LOGI(TAG, "Setting up nvs flash for WiFi.");

    ret = nvs_flash_init();

#if defined(CONFIG_IDF_TARGET_ESP8266)
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
#else
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES
          ||
        ret == ESP_ERR_NVS_NEW_VERSION_FOUND
       ) {

        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
#endif

    ESP_ERROR_CHECK(ret);
}
#endif


/*
 * main initialization for UART, optional ethernet, time, etc.
 */
int network_init(void)
{
    int ret = ESP_OK;
    TickType_t EthernetWaitDelayTicks = (1000 / portTICK_PERIOD_MS);

    ESP_LOGI(TAG, "Begin main init.");

    #ifdef DEBUG_WOLFSSL
    {
        ESP_LOGI(TAG, "wolfSSL debugging on.");
        wolfSSL_Debugging_ON();
        ESP_LOGI(TAG, "Debug ON");
    }
    /* TODO ShowCiphers(); */
    #endif

    /* Set time for cert validation.
     * Some lwIP APIs, including SNTP functions, are not thread safe. */
    ret = set_time(); /* need to setup NTP before WiFi */

    /*
     * here we have one of three options:
     *
     * Wired Ethernet: USE_ENC28J60
     *
     * WiFi Access Point: WOLFSSH_SERVER_IS_AP
     *
     * WiFi Station: WOLFSSH_SERVER_IS_STA
     **/
    #if defined(USE_ENC28J60)
    {
        /* wired ethernet */
        ESP_LOGI(TAG, "Found USE_ENC28J60 config.");
        init_ENC28J60(MY_MAC_ADDRESS);
    }

    #elif defined(CONFIG_EXAMPLE_USE_OPENETH)
    {
        openeth_init();
    }
    
    #elif defined(WOLFSSH_SERVER_IS_AP)
    {
        /* acting as an access point */
        init_nvsflash();

        ESP_LOGI(TAG, "Begin setup WiFi Soft AP.");
        wifi_init_softap();
        ESP_LOGI(TAG, "End setup WiFi Soft AP.");
    }

    #elif defined(WOLFSSH_SERVER_IS_STA)
    {
        /* acting as a WiFi Station (client) */
        init_nvsflash();

        ESP_LOGI(TAG, "Begin setup WiFi STA.");
        wifi_init_sta();
        ESP_LOGI(TAG, "End setup WiFi STA.");
    }
    #else
    {
        /* we should never get here */
        while (1)
        {
            ESP_LOGE(TAG,
                "ERROR: No network is defined... choose USE_ENC28J60, \
                            WOLFSSH_SERVER_IS_AP, or WOLFSSH_SERVER_IS_STA ");
            vTaskDelay(EthernetWaitDelayTicks ? EthernetWaitDelayTicks : 1);
        }
    }
    #endif

    while (NoEthernet()) {
        ESP_LOGI(TAG,"Waiting for ethernet...");
        vTaskDelay(EthernetWaitDelayTicks ? EthernetWaitDelayTicks : 1);
    }

    ESP_LOGI(TAG,"inet_pton"); /* TODO */

    /* Once we are connected to the network, start & wait for NTP time */
    ret = set_time_wait_for_ntp();

    if (ret < -1) {
        /* a value of -1 means there was no NTP server, so no need to wait */
        ESP_LOGI(TAG, "Waiting 10 more seconds for NTP to complete." );
        vTaskDelay(10000 / portTICK_PERIOD_MS); /* brute-force solution */
        esp_show_current_datetime();
    }
    return ret;
}

