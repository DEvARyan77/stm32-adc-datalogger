#ifndef LOGGER_H
#define LOGGER_H

#define LOG_LINE_MAX 128

void Logger_Init(void);
void Logger_LogInfo(const char *msg);
void Logger_LogWarning(const char *msg);
void Logger_LogError(const char *msg);

#endif
