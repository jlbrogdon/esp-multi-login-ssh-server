#ifndef __SSH_CONSOLE_VFS_H__
#define __SSH_CONSOLE_VFS_H__

#include "sdkconfig.h"
#include <wolfssh/ssh.h>
#include "ssh_server.h"

#define SSH_VFS_CONSOLE_PATH "/ssh_console"

typedef enum {
  THREAD_LOCAL_STORAGE_SYS_RESERVED_0 = 0,
  THREAD_LOCAL_STORAGE_SSH_VFS_CONSOLE_SSH_CTX,
  THREAD_LOCAL_STORAGE_NUM_ENTRIES
} thread_local_storage_e;

#ifdef CONFIG_FREERTOS_THREAD_LOCAL_STORAGE_POINTERS
    #if (CONFIG_FREERTOS_THREAD_LOCAL_STORAGE_POINTERS < 2)
        #error "CONFIG_FREERTOS_THREAD_LOCAL_STORAGE_POINTERS (must be >= 2)"
    #endif // if (CONFIG_FREERTOS_THREAD_LOCAL_STORAGE_POINTERS < THREAD_LOCAL_STORAGE_NUM_ENTRIES)
#endif // ifdef CONFIG_FREERTOS_THREAD_LOCAL_STORAGE_POINTERS

extern int ssh_vfs_console_init(void);
extern int ssh_task_console_init(thread_ctx_t* pThreadCtx);
extern void ssh_task_console_deinit(void);

extern void register_exit_ssh_session_command(void);

#endif // ifndef __SSH_CONSOLE_VFS_H__
