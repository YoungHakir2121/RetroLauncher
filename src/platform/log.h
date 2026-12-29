#ifndef RETROLAUNCH_LOG_H
#define RETROLAUNCH_LOG_H

#include "retrolaunch.h"

#include <stdarg.h>

/*
 * Append-based, thread-safe, size-bounded UTF-8 log.
 *
 * File: <data_root>/logs/launcher.log. Every line is
 *   YYYY-MM-DDThh:mm:ssZ [LEVEL] message
 * Messages are truncated at RL_LOG_LINE_MAX bytes, control characters are
 * escaped so a message can never forge extra log lines, and non-UTF-8 bytes
 * are replaced. When the file reaches RL_LOG_ROTATE_BYTES the existing log
 * is renamed to launcher.1.log (the previous launcher.1.log is the only file
 * ever replaced, and only by a complete older log) before writing continues
 * in a fresh launcher.log. Existing logs are never truncated at startup.
 */

typedef enum {
    RL_LOG_DEBUG = 0,
    RL_LOG_INFO = 1,
    RL_LOG_WARN = 2,
    RL_LOG_ERROR = 3
} rl_log_level;

#define RL_LOG_LINE_MAX 2048u
#define RL_LOG_ROTATE_BYTES (4u * 1024u * 1024u)
#define RL_LOG_BACKUP_NAME "launcher.1.log"

/* Opens (appending) the log file, creating the logs directory if required.
 * Only one log can be open at a time. Returns 0 on failure (e describes why). */
int rl_log_open(const char *data_root, rl_err *e);
/* Closes the log; safe to call when no log is open. */
void rl_log_close(void);
int rl_log_is_open(void);
/* Messages below the minimum level are dropped. Default minimum: RL_LOG_INFO. */
void rl_log_set_minimum_level(rl_log_level level);
/* Writes one formatted line. Returns 0 when no log is open or the write
 * failed; a failed write disables logging until rl_log_open is called again so
 * repeated failures cannot slow the application down. */
int rl_log_printf(rl_log_level level, const char *fmt, ...);
int rl_log_vprintf(rl_log_level level, const char *fmt, va_list args);
/* Reports an rl_err record at error level. */
int rl_log_error(const rl_err *e);
/* Current log file path (empty when none was opened). */
const char *rl_log_path(void);

#endif
