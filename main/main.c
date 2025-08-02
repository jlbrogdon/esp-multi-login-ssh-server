/* main.c
 *
 * Copyright (C) 2014-2024 wolfSSL Inc.
 *
 * This file is part of wolfSSH.
 *
 * wolfSSH is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * wolfSSH is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with wolfSSH.  If not, see <http://www.gnu.org/licenses/>.
 *
 * Adapted from Public Domain Espressif ENC28J60 Example
 *
 * https://github.com/espressif/esp-idf/blob/047903c612e2c7212693c0861966bf7c83430ebf/examples/ethernet/enc28j60/main/enc28j60_example_main.c#L1
 *
 */

#include "console.h"
#include "main.h"
#include "network.h"

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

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

#include "ssh_server.h"
#include "ssh_vfs_console.h"

/* logging
 *
 * see
 *   https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/system/log.html
 *   https://github.com/wolfSSL/wolfssl/blob/master/wolfssl/wolfcrypt/logging.h
 */
#ifdef LOG_LOCAL_LEVEL
    #undef LOG_LOCAL_LEVEL
#endif
#define LOG_LOCAL_LEVEL ESP_LOG_INFO
#include <esp_log.h>

#define THIS_MAX_MAIN_STACK_SIZE 6000

/* 10 seconds, used for heartbeat message in thread */
static TickType_t DelayTicks = (60000 / portTICK_PERIOD_MS);

static const char *TAG = "ESP Multi-login SSH Server";

void app_main(void)
{
    int stack_start = 0;
    int ret;
    
    ESP_LOGI(TAG, "------------------ ESP Multi-login SSH Server -----------------");
    ESP_LOGI(TAG, "--------------------------------------------------------");
    ESP_LOGI(TAG, "--------------------------------------------------------");
    ESP_LOGI(TAG, "---------------------- BEGIN MAIN ----------------------");
    ESP_LOGI(TAG, "--------------------------------------------------------");
    ESP_LOGI(TAG, "--------------------------------------------------------");
#ifdef CONFIG_ESP_MAIN_TASK_STACK_SIZE
    ESP_LOGI(TAG, "ESP_TASK_MAIN_STACK: %d", CONFIG_ESP_MAIN_TASK_STACK_SIZE);
    if (CONFIG_ESP_MAIN_TASK_STACK_SIZE > THIS_MAX_MAIN_STACK_SIZE) {
        ESP_LOGW(TAG, "Warning: excessively large main task size!");
    }
#endif
#ifdef ESP_TASK_MAIN_STACK
    ESP_LOGI(TAG, "ESP_TASK_MAIN_STACK: %d", ESP_TASK_MAIN_STACK);
#endif
#ifdef TASK_EXTRA_STACK_SIZE
    ESP_LOGI(TAG, "TASK_EXTRA_STACK_SIZE: %d", TASK_EXTRA_STACK_SIZE);
#endif
#ifdef INCLUDE_uxTaskGetStackHighWaterMark
    ESP_LOGI(TAG, "CONFIG_ESP_MAIN_TASK_STACK_SIZE = %d bytes (%d words)",
                   CONFIG_ESP_MAIN_TASK_STACK_SIZE,
                   (int)(CONFIG_ESP_MAIN_TASK_STACK_SIZE / sizeof(void*)));

    /* Returns the high water mark of the stack associated with xTask. That is,
     * the minimum free stack space there has been (in bytes not words, unlike
     * vanilla FreeRTOS) since the task started. The smaller the returned
     * number the closer the task has come to overflowing its stack.
     * see https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/system/freertos_idf.html
     */
    stack_start = uxTaskGetStackHighWaterMark(NULL);
    ESP_LOGI(TAG, "Stack Start HWM: %d bytes", stack_start);
#endif
    ESP_LOGI(TAG, "SERVER_SESSION_STACK_SIZE: %d bytes",
                   SERVER_SESSION_STACK_SIZE);
#ifdef ESP_ENABLE_WOLFSSH
    ESP_LOGI(TAG, "SSH DEFAULT_WINDOW_SZ:     %d bytes",
                   DEFAULT_WINDOW_SZ);
#else
    #error "ESP_ENABLE_WOLFSSH must be enabled for this project"
#endif

ESP_LOGI(TAG, "Initializing console system");
console_system_init();

/* Register VFS driver for ssh consoles */
ESP_LOGI(TAG, "Initializing SSH VFS console");
ssh_vfs_console_init();

#if defined(HAVE_VERSION_EXTENDED_INFO)
    esp_ShowExtendedSystemInfo();
#endif

     ret=network_init();

    /* Note that by the time we get here, the scheduler is already running!
     * See https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/system/freertos.html#esp-idf-freertos-applications
     * Unlike Vanilla FreeRTOS, users must not call vTaskStartScheduler();
     *
     * All of the tasks are at the same, highest idle priority, so they will
     * all get equal attentiom when priority was set to
     *   configMAX_PRIORITIES - [1,2,3]
     * there was an odd WDT timeout warning.
     */

    if (ret) {
      ESP_LOGE(TAG, "Network init failed!!");
      for(;;);
    }
    
    ret=wolfSSH_Init();
    
    if (ret) {
      ESP_LOGE(TAG, "wolfSSH init failed!!");
    } else {

      ESP_LOGI(TAG, "Launching SSH server");      
      xTaskCreate(server_session, "server_session",
		  SERVER_SESSION_STACK_SIZE, NULL,
		  tskIDLE_PRIORITY, NULL);
    }
#ifndef NO_EXAMPLE_HEARTBEAT
    for (;;) {
        /* we're not actually doing anything here, other than a heartbeat message */
        ESP_LOGI(TAG,"wolfSSH Server main loop heartbeat!");

        taskYIELD();
        vTaskDelay(DelayTicks ? DelayTicks : 1); /* Minimum delay = 1 tick */
    }
#endif

} /* app_main */
