#include <iostream>
#include <windows.h>

typedef DWORD(WINAPI* AverageThreadFunc)(void*);

struct ThreadData {
    int* arr;
    int size;
    int min_index;
    int max_index;
    double average;
};

DWORD WINAPI min_max(void* param) {
    ThreadData* data = reinterpret_cast<ThreadData*>(param);
    if (data == nullptr || data->arr == nullptr || data->size <= 0) {
        return 1;
    }

    int min_idx = 0;
    int max_idx = 0;

    for (int i = 1; i < data->size; ++i) {
        if (data->arr[i] < data->arr[min_idx]) {
            min_idx = i;
        }
        Sleep(7);

        if (data->arr[i] > data->arr[max_idx]) {
            max_idx = i;
        }
        Sleep(7);
    }

    data->min_index = min_idx;
    data->max_index = max_idx;

    std::cout << "Минимальный элемент: " << data->arr[min_idx] << std::endl;
    std::cout << "Максимальный элемент: " << data->arr[max_idx] << std::endl;

    return 0;
}

int main() {
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);

    int size = 0;
    std::cout << "Введите размер массива: ";
    std::cin >> size;

    if (size <= 0) {
        std::cout << "Размер массива должен быть больше 0." << std::endl;
        return 1;
    }

    int* arr = new int[size];
    std::cout << "Введите элементы массива:" << std::endl;
    for (int i = 0; i < size; ++i) {
        std::cin >> arr[i];
    }

    ThreadData data;
    data.arr = arr;
    data.size = size;
    data.min_index = 0;
    data.max_index = 0;
    data.average = 0.0;

    HMODULE hLib = LoadLibraryA("Dll1.dll");
    if (hLib == nullptr) {
        std::cout << "Не удалось загрузить Dll1.dll!" << std::endl;
        delete[] arr;
        return 1;
    }

    AverageThreadFunc avgProc = reinterpret_cast<AverageThreadFunc>(GetProcAddress(hLib, "average"));
    if (avgProc == nullptr) {
        std::cout << "Не удалось найти функцию average в Dll1.dll!" << std::endl;
        FreeLibrary(hLib);
        delete[] arr;
        return 1;
    }

    DWORD idMinMax = 0;
    DWORD idAverage = 0;

    HANDLE hMinMax = CreateThread(nullptr, 0, min_max, &data, 0, &idMinMax);
    if (hMinMax == nullptr) {
        FreeLibrary(hLib);
        delete[] arr;
        return GetLastError();
    }

    HANDLE hAverage = CreateThread(nullptr, 0, avgProc, &data, 0, &idAverage);
    if (hAverage == nullptr) {
        WaitForSingleObject(hMinMax, INFINITE);
        CloseHandle(hMinMax);
        FreeLibrary(hLib);
        delete[] arr;
        return GetLastError();
    }

    WaitForSingleObject(hMinMax, INFINITE);
    WaitForSingleObject(hAverage, INFINITE);

    CloseHandle(hMinMax);
    CloseHandle(hAverage);

    FreeLibrary(hLib);

    int avgInt = static_cast<int>(data.average);
    arr[data.min_index] = avgInt;
    arr[data.max_index] = avgInt;

    std::cout << "Измененный массив:" << std::endl;
    for (int i = 0; i < size; ++i) {
        std::cout << arr[i] << " ";
    }
    std::cout << std::endl;

    delete[] arr;
    return 0;
}