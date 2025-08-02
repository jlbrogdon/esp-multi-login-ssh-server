/* ssh_vfs_console.c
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
#include <stdio.h>
#include <fcntl.h>
#include <esp_vfs.h>
#include <esp_console.h>
#include "ssh_vfs_console.h"

/* wolfSSH */
#include <wolfssh/ssh.h>

/* FreeRTOS */
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

static const char* TAG="SSH VFS CONSOLE";

#define SSH_VFS_CONSOLE_IO_SEM_WAIT_TIMEOUT_IN_TICKS pdMS_TO_TICKS(5000)
static SemaphoreHandle_t ssh_vfs_console_io_sem = NULL;

static void reset_thread_context(int index, void* ptr)
{

  switch(index) {
    case THREAD_LOCAL_STORAGE_SSH_VFS_CONSOLE_SSH_CTX: {
        /* Not completely necessary, but clear out the TLS for the 
         *  SSH context.  That could be a signal that the SSH session has ended
        */
        vTaskSetThreadLocalStoragePointer(NULL,index,(void*)NULL);
    }
    break;
  
    default:
      break;
  }
}

static void* get_thread_context()
{
  return pvTaskGetThreadLocalStoragePointer(NULL,THREAD_LOCAL_STORAGE_SSH_VFS_CONSOLE_SSH_CTX);
}

static void set_thread_context(void *ctx,TlsDeleteCallbackFunction_t reset_context_cb)
{
  vTaskSetThreadLocalStoragePointerAndDelCallback(NULL,
                                                  THREAD_LOCAL_STORAGE_SSH_VFS_CONSOLE_SSH_CTX,
                                                  (void *)ctx,
                                                  reset_context_cb);
}

static ssize_t ssh_vfs_console_read(int fd, void* buf, size_t size)
{
  thread_ctx_t* pThreadCtx = (thread_ctx_t*) get_thread_context();
  WOLFSSH* pWOLFSSH = pThreadCtx->ssh;
  if (xSemaphoreTake(ssh_vfs_console_io_sem,(TickType_t)SSH_VFS_CONSOLE_IO_SEM_WAIT_TIMEOUT_IN_TICKS) != pdTRUE) {
    return -1;
  }
  ssize_t ret = wolfSSH_stream_read(pWOLFSSH, (byte*) buf, (word32) size);
  xSemaphoreGive(ssh_vfs_console_io_sem);
  return (ret);
}

static ssize_t ssh_vfs_console_write(int fd, const void* buf, size_t size)
{
  ssize_t count;
  ssize_t sub_size;
  ssize_t ret;
  byte *buf_ptr_sub_start;
  byte *buf_ptr_sub_end;
  byte cr='\r';
  byte lf='\n';
  byte *crlf=(byte*)"\r\n";
  thread_ctx_t* pThreadCtx = (thread_ctx_t*) get_thread_context();
  WOLFSSH* pWOLFSSH = pThreadCtx->ssh;

  if (xSemaphoreTake(ssh_vfs_console_io_sem,(TickType_t)SSH_VFS_CONSOLE_IO_SEM_WAIT_TIMEOUT_IN_TICKS) != pdTRUE) {
    return -1;
  }

  buf_ptr_sub_start = (byte*)buf;
  count=0;
  while ((size - count) > 0) {
    /* Find the newlines, and the number of bytes to the newlines */
    /* If no newlines are found for the rest of the string, set end to remaining string length. */
    buf_ptr_sub_end = (byte *)strstr((char*)buf_ptr_sub_start,"\n");
    if (!buf_ptr_sub_end) {
      buf_ptr_sub_end = buf_ptr_sub_start + (size-count) - 1;
    }
    sub_size = buf_ptr_sub_end - buf_ptr_sub_start + 1;

    if ((sub_size > 1) && (*(buf_ptr_sub_end-1) == cr)) {
      /* Handle crlf */
      /* Don't send another cr for this substring */
      ret = wolfSSH_stream_send(pWOLFSSH,buf_ptr_sub_start,sub_size);
      if (ret <= 0) {
        /* Error exit #1 */
        goto ssh_vfs_console_write_exit;
      }
    } else if (((count+sub_size) < size) && (*(buf_ptr_sub_end+1) == cr)) {
      /* Handle lfcr */
      /* Adjust sub_size and buf_ptr_sub_str to include cr (part of original string) */
      sub_size += 1;
      buf_ptr_sub_end += 1;

      ret = wolfSSH_stream_send(pWOLFSSH,buf_ptr_sub_start,sub_size);
      if (ret <= 0) {
        /* Error exit #2 */
        goto ssh_vfs_console_write_exit;
      }
    } else if ((sub_size > 0) && (*buf_ptr_sub_end == lf)) {
      /* Handle lf only */
      /* Send one less byte (original substring lf), and then send crlf, keeping the sub_size as original */

      ret = wolfSSH_stream_send(pWOLFSSH,buf_ptr_sub_start,sub_size-1);
      if (ret <= 0) {
        /* Error exit #3 */
        goto ssh_vfs_console_write_exit;
      }

      ret = wolfSSH_stream_send(pWOLFSSH,crlf,2);
      if (ret <= 0) {
        /* Error exit #4 */
        goto ssh_vfs_console_write_exit;
      }
    } else {
      /* Handle no lf - print string as is. */
      ret = wolfSSH_stream_send(pWOLFSSH,buf_ptr_sub_start,sub_size);
      if (ret <= 0) {
        /* Error exit #5 */
        goto ssh_vfs_console_write_exit;
      }
    }
    /* Update count and point to next sub_string*/
    count += sub_size;
    buf_ptr_sub_start = buf_ptr_sub_end+1;
  }
  /* Success exit */
  ret=count;

ssh_vfs_console_write_exit:
  xSemaphoreGive(ssh_vfs_console_io_sem);
  return(ret);
}

static int ssh_vfs_console_open(const char * path, int flags, int mode)
{
  return 0;
}

static int ssh_vfs_console_close(int fd)
{
  return 0;
}

static int ssh_vfs_console_fstat(int fd, struct stat * st)
{
  int retval=-1;

  if (xSemaphoreTake(ssh_vfs_console_io_sem,(TickType_t) SSH_VFS_CONSOLE_IO_SEM_WAIT_TIMEOUT_IN_TICKS) != pdTRUE) {
    return -1;
  }

  retval = fstat(fd,st);

  xSemaphoreGive(ssh_vfs_console_io_sem);

  return retval;
}

static int ssh_vfs_console_fcntl(int fd, int cmd, int arg)
{
  int retval=-1;

  if (xSemaphoreTake(ssh_vfs_console_io_sem,(TickType_t) SSH_VFS_CONSOLE_IO_SEM_WAIT_TIMEOUT_IN_TICKS) != pdTRUE) {
    return -1;
  }

  retval = fcntl(fd,cmd,arg);

  xSemaphoreGive(ssh_vfs_console_io_sem);

  return retval;
}

static int ssh_vfs_console_fsync(int fd)
{
  int retval=-1;

  if (xSemaphoreTake(ssh_vfs_console_io_sem,(TickType_t) SSH_VFS_CONSOLE_IO_SEM_WAIT_TIMEOUT_IN_TICKS) != pdTRUE) {
    return -1;
  }

  retval = fsync(fd);

  xSemaphoreGive(ssh_vfs_console_io_sem);

  return retval;
}

#ifdef CONFIG_VFS_SUPPORT_TERMIOS

static int ssh_vfs_console_tcsetattr(int fd, int optional_actions, const struct termios *p)
{
  int retval=-1;

  if (xSemaphoreTake(ssh_vfs_console_io_sem,(TickType_t) SSH_VFS_CONSOLE_IO_SEM_WAIT_TIMEOUT_IN_TICKS) != pdTRUE) {
    return -1;
  }

  retval = tcsetattr(fd, optional_actions, p);

  xSemaphoreGive(ssh_vfs_console_io_sem);

  return retval;
}

static int ssh_vfs_console_tcgetattr(int fd, struct termios *p)
{
  int retval=-1;

  if (xSemaphoreTake(ssh_vfs_console_io_sem,(TickType_t) SSH_VFS_CONSOLE_IO_SEM_WAIT_TIMEOUT_IN_TICKS) != pdTRUE) {
    return -1;
  }

  retval = tcgetattr(fd, p);

  xSemaphoreGive(ssh_vfs_console_io_sem);

  return retval; 
}

static int ssh_vfs_console_tcdrain(int fd)
{
  int retval=-1;

  if (xSemaphoreTake(ssh_vfs_console_io_sem,(TickType_t) SSH_VFS_CONSOLE_IO_SEM_WAIT_TIMEOUT_IN_TICKS) != pdTRUE) {
    return -1;
  }

  retval = tcdrain(fd);

  xSemaphoreGive(ssh_vfs_console_io_sem);

  return retval;  
}

static int ssh_vfs_console_tcflush(int fd, int select)
{
  int retval=-1;

  if (xSemaphoreTake(ssh_vfs_console_io_sem,(TickType_t) SSH_VFS_CONSOLE_IO_SEM_WAIT_TIMEOUT_IN_TICKS) != pdTRUE) {
    return -1;
  }

  retval = tcflush(fd, select);

  xSemaphoreGive(ssh_vfs_console_io_sem);

  return retval;   
}

#endif // CONFIG_VFS_SUPPORT_TERMIOS

 static esp_vfs_t ssh_vfs_console = {
  .flags = ESP_VFS_FLAG_DEFAULT,      // Default flags for the VFS
  .write = &ssh_vfs_console_write,   // Pointer to the write function
  .open = &ssh_vfs_console_open,     // Pointer to the open function
  .fstat = &ssh_vfs_console_fstat,   // Pointer to the fstat function
  .close = &ssh_vfs_console_close,   // Pointer to the close function
  .read = &ssh_vfs_console_read,     // Pointer to the read function
  .fcntl = &ssh_vfs_console_fcntl,   // Pointer to the fcntl function
  .fsync = &ssh_vfs_console_fsync,   // Pointer to the fsync function
#ifdef CONFIG_VFS_SUPPORT_TERMIOS
  .tcsetattr = &ssh_vfs_console_tcsetattr, // Pointer to the tcsetattr function
  .tcgetattr = &ssh_vfs_console_tcgetattr, // Pointer to the tcgetattr function
  .tcdrain = &ssh_vfs_console_tcdrain,     // Pointer to the tcdrain function
  .tcflush = &ssh_vfs_console_tcflush,     // Pointer to the tcflush function
#endif // CONFIG_VFS_SUPPORT_TERMIOS
};

static void ssh_vfs_console_register(void)
{
  ESP_ERROR_CHECK(esp_vfs_register(SSH_VFS_CONSOLE_PATH, &ssh_vfs_console, NULL)); // Register the VFS under ssh_vfs_console_PATH
}

int ssh_vfs_console_init(void)
{
  ssh_vfs_console_io_sem = xSemaphoreCreateMutex();

  if (!ssh_vfs_console_io_sem) {
    ESP_LOGE(TAG,"Could not create SSH VFS Console semaphore");
    return -1;
  }

  ssh_vfs_console_register();
  return 0;
}

int ssh_task_console_init(thread_ctx_t* pThreadCtx)
{
  FILE* fp_read = NULL;
  FILE* fp_write = NULL;

  /* Store SSH context for the worker task 
  *  This will be cleaned up by the reset_ssh_vfs_console_tls callback
  */
  set_thread_context((void *)pThreadCtx,reset_thread_context);

  /* Redirect STDIO console files */
  fp_read = fopen(SSH_VFS_CONSOLE_PATH,"r");
  if (!fp_read) goto ssh_task_console_init_fail;

  fp_write = fopen(SSH_VFS_CONSOLE_PATH,"w");
  if (!fp_write) goto ssh_task_console_init_fail;

  _REENT_STDIN(_REENT) = fp_read;
  _REENT_STDOUT(_REENT) = fp_write;
  _REENT_STDERR(_REENT) = fp_write;

  // Alternative implementation
  // int stdin_fd  = -1;
  // int stdout_fd = -1;
  // stdin_fd = open(SSH_VFS_CONSOLE_PATH,O_RDONLY,"r");
  // if (-1 == stdin_fd) goto init_ssh_vfs_console_fail;
  // stdin = fdopen(stdin_fd,"r");
  // if (!stdin) goto init_ssh_vfs_console_fail;
  // stdout_fd = open(SSH_VFS_CONSOLE_PATH,O_WRONLY | O_CREAT | O_TRUNC,"w");
  // if (-1 == stdout_fd) goto init_ssh_vfs_console_fail;
  // stdout = fdopen(stdout_fd,"w");
  // if (!stdout) goto init_ssh_vfs_console_fail;

  return 0;

ssh_task_console_init_fail:
  perror("Error initializing socket console");
  return -1;
}

void ssh_task_console_deinit(void)
{
  /* Close the STDIO file handles, and restore the default */

  if (_REENT_STDIN(_REENT) != _REENT_STDIN(_GLOBAL_REENT)) {
    fclose(_REENT_STDIN(_REENT));
    _REENT_STDIN(_REENT) = _REENT_STDIN(_GLOBAL_REENT);
  }

  if (_REENT_STDOUT(_REENT) != _REENT_STDOUT(_GLOBAL_REENT)) {
    if (_REENT_STDERR(_REENT) != _REENT_STDOUT(_REENT)) {
      /* If tasks's STDERR != STDOUT, go ahead and close the task STDOUT
      *   Otherwise, don't close the STDOUT here
      *   We'll catch it below when we close STDERR
      */
      fclose(_REENT_STDOUT(_REENT));
    }
    _REENT_STDOUT(_REENT) = _REENT_STDOUT(_GLOBAL_REENT);
  }

  if (_REENT_STDERR(_REENT) != _REENT_STDERR(_GLOBAL_REENT)) {
    fclose(_REENT_STDERR(_REENT));
    _REENT_STDERR(_REENT) = _REENT_STDERR(_GLOBAL_REENT);
  }
}
