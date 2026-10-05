#pragma once

#include <windows.h>

struct ThreadData {
    int* arr;
    int size;
    int min_index;
    int max_index;
    double average;
};

extern "C" {
    __declspec(dllexport) DWORD WINAPI average(void* param);
}