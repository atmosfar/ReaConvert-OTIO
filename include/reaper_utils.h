#pragma once

#include "reaper_plugin_functions.h"
#include <cstdio>
#include <cstdarg>
#include <string>
#include <vector>

extern HWND g_hwnd;

class FileProjectStateContext : public ProjectStateContext {
public:
    FileProjectStateContext(FILE* fp) : m_fp(fp), m_temp_flag(0) {}
    virtual ~FileProjectStateContext() {}

    virtual void AddLine(const char* fmt, ...) override {
        va_list args;
        va_start(args, fmt);
        vfprintf(m_fp, fmt, args);
        va_end(args);
        fprintf(m_fp, "\n");
    }

    virtual int GetLine(char* buf, int buflen) override { return -1; }
    virtual INT64 GetOutputSize() override { return -1; }
    virtual int GetTempFlag() override { return m_temp_flag; }
    virtual void SetTempFlag(int flag) override { m_temp_flag = flag; }

private:
    FILE* m_fp;
    int m_temp_flag;
};
