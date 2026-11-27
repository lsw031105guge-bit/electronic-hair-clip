#include "config.h"
#include <Arduino.h>
#include <stdio.h>
#include <stdarg.h>

void earring_log(const char *tag, const char *fmt, ...)
{
    char buf[160];
    int n = snprintf(buf, sizeof(buf), "[%s] ", tag ? tag : "?");
    if (n < 0 || n >= (int)sizeof(buf)) {
        n = 0;
    }
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf + n, sizeof(buf) - n, fmt, ap);
    va_end(ap);
    Serial.println(buf);
}
