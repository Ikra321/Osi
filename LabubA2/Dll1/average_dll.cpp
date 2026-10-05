#include "average_dll.h"

extern "C" {
    __declspec(dllexport) DWORD WINAPI average(void* param) {
        ThreadData* data = reinterpret_cast<ThreadData*>(param);
        if (data == nullptr || data->arr == nullptr || data->size <= 0) {
            return 1;
        }

        long long sum = 0;
        for (int i = 0; i < data->size; ++i) {
            sum += data->arr[i];
        }

        data->average = static_cast<double>(sum) / data->size;
        return 0;
    }
}