/* console.c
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
#include "console.h"
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <unistd.h>
#include <sys/reent.h>
#include <inttypes.h> // Required for PRIu64
#include "esp_system.h"
#include "esp_log.h"
#include "esp_console.h"
#include "driver/uart_vfs.h"
#include "driver/uart.h"
#include "linenoise/linenoise.h"
#include "argtable3/argtable3.h"
#include "esp_vfs_fat.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "soc/soc_caps.h"
#include "cmd_system.h"
#include "cmd_wifi.h"
#include "cmd_nvs.h"
#include "ssh_vfs_console.h"

/*
 * We warn if a secondary serial console is enabled. A secondary serial console is always output-only and
 * hence not very useful for interactive console applications. If you encounter this warning, consider disabling
 * the secondary serial console in menuconfig unless you know what you are doing.
 */
#if SOC_USB_SERIAL_JTAG_SUPPORTED
#if !CONFIG_ESP_CONSOLE_SECONDARY_NONE
#warning "A secondary serial console is not useful when using the console component. Please disable it in menuconfig."
#endif
#endif

#ifdef CONFIG_ESP_CONSOLE_USB_CDC
#error This example is incompatible with USB CDC console. Please try "console_usb" example instead.
#endif // CONFIG_ESP_CONSOLE_USB_CDC

#ifdef CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG
#error This example is incompatible with USB serial JTAG console.
#endif // CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG

static const char* TAG = "SSH Console Loop";
#define PROMPT_STR CONFIG_IDF_TARGET

/* Console command history can be stored to and loaded from a file.
 * The easiest way to do this is to use FATFS filesystem on top of
 * wear_levelling library.
 */
#if CONFIG_STORE_HISTORY

#define MOUNT_PATH "/data"
#define HISTORY_PATH MOUNT_PATH "/history.txt"

static void initialize_filesystem(void)
{
    static wl_handle_t wl_handle;
    const esp_vfs_fat_mount_config_t mount_config = {
            .max_files = 4,
            .format_if_mount_failed = true
    };
    esp_err_t err = esp_vfs_fat_spiflash_mount_rw_wl(MOUNT_PATH, "storage", &mount_config, &wl_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to mount FATFS (%s)", esp_err_to_name(err));
        return;
    }
}
#endif // CONFIG_STORE_HISTORY

static void initialize_nvs(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK( nvs_flash_erase() );
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

static void initialize_console(void)
{    
    /* Initialize the console */
    esp_console_config_t console_config = {
            .max_cmdline_args = 8,
            .max_cmdline_length = 256,
#if CONFIG_LOG_COLORS
            .hint_color = atoi(LOG_COLOR_CYAN)
#endif
    };
    ESP_ERROR_CHECK( esp_console_init(&console_config) );
}

  static void linenoise_init(void) {
    /* Configure linenoise line completion library */
    /* Enable multiline editing. If not set, long commands will scroll within
     * single line.
     */
    linenoiseSetMultiLine(1);

    /* Tell linenoise where to get command completions and hints */
    linenoiseSetCompletionCallback(&esp_console_get_completion);
    linenoiseSetHintsCallback((linenoiseHintsCallback*) &esp_console_get_hint);

    /* Set command history size */
    linenoiseHistorySetMaxLen(100);

#if CONFIG_STORE_HISTORY
    /* Load command history from filesystem */
    linenoiseHistoryLoad(HISTORY_PATH);
#endif
}

void console_system_init(void)
{
  initialize_nvs();

#if CONFIG_STORE_HISTORY
  ESP_LOGI(TAG, "Initializing filesystem");  
  initialize_filesystem();
  ESP_LOGI(TAG, "Command history enabled");
#else // CONFIG_STORE_HISTORY
  ESP_LOGI(TAG, "Command history disabled");
#endif // CONFIG_STORE_HISTORY

  ESP_LOGI(TAG, "Initializing console");
  initialize_console();

  ESP_LOGI(TAG, "Registering help commands");  
    /* Register commands */
  esp_console_register_help_command();
  
  ESP_LOGI(TAG, "Registering common commands");    
  register_system_common();

#if SOC_LIGHT_SLEEP_SUPPORTED
  ESP_LOGI(TAG, "Registering system light sleep commands");
  register_system_light_sleep();
#endif
  
#if SOC_DEEP_SLEEP_SUPPORTED
  ESP_LOGI(TAG, "Registering deep sleep commands");  
  register_system_deep_sleep();
#endif

#if SOC_WIFI_SUPPORTED
  //  ESP_LOGI(TAG, "Registering wifi commands");    
  // register_wifi();
#endif
 
  ESP_LOGI(TAG, "Registering nvs commands");    
  register_nvs();
}

int console_loop(thread_ctx_t* pThreadCtx)
{
  char *line;
  int ret;
  esp_err_t err;

  linenoise_init();

  /* Prompt to be printed before each line.
   * This can be customized, made dynamic, etc.
   */
  const char* prompt = LOG_COLOR_I PROMPT_STR "> " LOG_RESET_COLOR;

  printf("\r\n"
         "This is an example of ESP-IDF console component.\r\n"
         "Type 'help' to get the list of commands.\r\n"
         "Use UP/DOWN arrows to navigate through command history.\r\n"
         "Press TAB when typing command name to auto-complete.\r\n"
         "Press Enter or Ctrl+C will terminate the console environment.\r\n\r\n");

  /* Main loop */
  while(true) {
    if (!pThreadCtx->nonBlock) {
      line = linenoise(prompt);
      if (line == NULL) break;
    } else {
      struct linenoiseState ls;
      char buf[1024];

      linenoiseEditStart(&ls,fileno(stdin),fileno(stdout),buf,sizeof(buf),prompt);

      while(true) {
        /* Asynchronous mode using the multiplexing API: wait for
        * data on stdin, and simulate async data coming from some source
        * using the select(2) timeout. */
        int fd = -1;
        fd_set readfds;
        struct timeval tv;
        int retval;
       
        fd = wolfSSH_get_fd(pThreadCtx->ssh);
        FD_ZERO(&readfds);
        FD_SET(fd, &readfds);

        tv.tv_sec = 0; // 0.5 sec timeout
        tv.tv_usec = 500000;

        retval = select(fd+1, &readfds, NULL, NULL, &tv);
        
        if (retval == -1) {
	        perror("select()");
	        return(1);
        } else if (retval) {
	          line = linenoiseEditFeed(&ls);
	          /* A NULL return means: line editing is continuing.
	          * Otherwise the user hit enter or stopped editing
	          * (CTRL+C/D). */
	          if (line != linenoiseEditMore) break;
        }
      } // while (true) -- inner
      linenoiseEditStop(&ls);
      if (line == NULL) return(-1); /* Ctrl+D/C. */
    } // if (!threadCtx->nonBlock)

    /* Add the command to the history if not empty*/
    if (line[0] != '\0') {
      linenoiseHistoryAdd(line);
#if CONFIG_STORE_HISTORY
      /* Save command history to filesystem */
      linenoiseHistorySave(HISTORY_PATH);
#endif
      /* Try to run the command */
      err = esp_console_run(line, &ret);
      if (err == ESP_ERR_NOT_FOUND) {
        printf("Unrecognized command\r\n");
      } else if (err == ESP_ERR_INVALID_ARG) {
        // command was empty
      } else if (err == ESP_OK && ret != ESP_OK) {
        printf("Command returned non-zero error code: 0x%x (%s)\r\n", ret, esp_err_to_name(ret));
      } else if (err != ESP_OK) {
        printf("Internal error: %s\r\n", esp_err_to_name(err));
      } else {
        printf("\r\n");
      }

      /* linenoise allocates line buffer on the heap, so need to free it */
      linenoiseFree(line);
    }
  } // while (true) -- outer, main loop
  return 0;
  // ESP_LOGE(TAG, "Error or end-of-input, terminating console");
  // esp_console_deinit();
}
