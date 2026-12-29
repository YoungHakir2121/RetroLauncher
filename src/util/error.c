#include "retrolaunch.h"
#include "util.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

const char *rl_error_name(int code) {
    switch (code) {
    case RL_OK: return "OK";
    case RL_E_INVAL: return "Invalid input";
    case RL_E_NOMEM: return "Out of memory";
    case RL_E_IO: return "File access error";
    case RL_E_DENIED: return "Access denied";
    case RL_E_NOTFOUND: return "Not found";
    case RL_E_EXISTS: return "Already exists";
    case RL_E_CANCELLED: return "Cancelled";
    case RL_E_NETWORK: return "Network error";
    case RL_E_TLS: return "Secure connection failed";
    case RL_E_TIMEOUT: return "Timed out";
    case RL_E_CHECKSUM: return "Integrity check failed";
    case RL_E_METADATA: return "Invalid game metadata";
    case RL_E_UNSUPPORTED: return "Unsupported";
    case RL_E_JAVA: return "No compatible Java runtime";
    case RL_E_PROCESS: return "Process error";
    case RL_E_OVERFLOW: return "Limit exceeded";
    default: return "Unknown error";
    }
}

void rl_clear_error(rl_err *e) {
    if (!e) return;
    e->code = RL_OK;
    e->text[0] = '\0';
}

int rl_fail(rl_err *e, int code, const char *fmt, ...) {
    va_list args;
    if (e) {
        e->code = code;
        va_start(args, fmt);
        e->text[0] = '\0';
        if (fmt) {
            int written = rl_vsnprintf(e->text, sizeof(e->text), fmt, args);
            if (written < 0) e->text[0] = '\0';
            e->text[sizeof(e->text) - 1u] = '\0';
        }
        va_end(args);
    }
    return 0;
}
