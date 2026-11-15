#include <windows.h>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

const int MaxLen = 20;
const int RecordSize = MaxLen + 1;
const char* EnvName = "Futruk";
const char* MutexName = "Mutex";
const char* HasMsgEvent = "HasMsg";
const char* HasSpaceEvent = "HasSpace";

struct Header {
    int capacity;
    int head;
    int tail;
    int count;
};

void ClearCinLine() {
    std::cin.clear();
    std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
}

bool GetEnvFileName(std::string& outName) {
    char* buf = nullptr;
    size_t len = 0;
    if (_dupenv_s(&buf, &len, EnvName) != 0 || buf == nullptr || len == 0) { //вот эта функция необыч ищет переменную среды по названию и выделяет под нее память
        std::free(buf); //если не найденно
        return false;
    }
    outName = buf;
    std::free(buf);
    return !outName.empty();
}

bool CreateQueueFile(const std::string& fileName, int capacity) {
    std::ofstream out(fileName, std::ios::binary | std::ios::trunc); //транк перезаписывает если уже существовал
    if (!out.is_open()) {
        return false;
    }
    Header h{ capacity, 0, 0, 0 };
    out.write(reinterpret_cast<const char*>(&h), sizeof(h));
    char empty[RecordSize]{};
    for (int i = 0; i < capacity; ++i) {
        out.write(empty, RecordSize);
    }
    return out.good();
}

bool TryReadOneMessage(const std::string& fileName, std::string& outMsg, int& leftCount, bool& ok) {
    ok = false;
    std::fstream file(fileName, std::ios::binary | std::ios::in | std::ios::out);
    if (!file.is_open()) {
        return false;
    }
    Header h{};
    file.read(reinterpret_cast<char*>(&h), sizeof(h));
    if (!file.good() || h.capacity <= 0 || h.count < 0 || h.count > h.capacity) {
        return false;
    }
    ok = true;
    if (h.count == 0) {
        return false;
    }

    std::streamoff pos = sizeof(Header) + static_cast<std::streamoff>(h.head) * RecordSize;
    file.seekg(pos, std::ios::beg);
    char msgBuf[RecordSize]{};
    file.read(msgBuf, RecordSize);
    msgBuf[MaxLen] = '\0';
    outMsg = msgBuf;

    char empty[RecordSize]{};
    file.seekp(pos, std::ios::beg);
    file.write(empty, RecordSize); //очищаем прочитанное сообщение

    h.head = (h.head + 1) % h.capacity;
    h.count -= 1; //в очереди стало на сообщение меньше
    leftCount = h.count;

    file.seekp(0, std::ios::beg);
    file.write(reinterpret_cast<const char*>(&h), sizeof(h));
    file.flush();
    return file.good();
}

void Close(HANDLE& h) {
    if (h != nullptr && h != INVALID_HANDLE_VALUE) {
        CloseHandle(h);
        h = nullptr;
    }
}

int main() {
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);
    setlocale(LC_ALL, "Russian");

    std::cout << "1 - ввести имя файла с консоли\n2 - взять из переменной среды (" << EnvName << ")\nВыбор: ";
    int mode = 0;
    if (!(std::cin >> mode)) {
        ClearCinLine();
        std::cout << "Неверный ввод.\n";
        return 1;
    }
    ClearCinLine();

    std::string fileName;
    if (mode == 1) {
        std::cout << "Имя файла: ";
        std::getline(std::cin, fileName);
        if (fileName.empty()) {
            std::cout << "Имя файла не может быть пустым.\n";
            return 1;
        }
    }
    else if (mode == 2) {
        if (!GetEnvFileName(fileName)) {
            std::cout << "Переменная среды " << EnvName << " не найдена.\n";
            return 1;
        }
        std::cout << "Файл из переменной среды: " << fileName << "\n";
    }
    else {
        std::cout << "Неверный выбор.\n";
        return 1;
    }

    int records = 0;
    std::cout << "Количество записей в файле: ";
    if (!(std::cin >> records) || records <= 0) {
        ClearCinLine();
        std::cout << "Некорректное количество записей.\n";
        return 1;
    }
    ClearCinLine();

    if (!CreateQueueFile(fileName, records)) {
        std::cout << "Ошибка создания файла.\n";
        return 1;
    }

    int senders = 0;
    std::cout << "Количество процессов Sender: ";
    if (!(std::cin >> senders) || senders <= 0) {
        ClearCinLine();
        std::cout << "Некорректное количество процессов.\n";
        return 1;
    }
    ClearCinLine();

    HANDLE hMutex = CreateMutexA(nullptr, FALSE, MutexName);
    HANDLE hHasMsg = CreateEventA(nullptr, TRUE, FALSE, HasMsgEvent);
    HANDLE hHasSpace = CreateEventA(nullptr, TRUE, TRUE, HasSpaceEvent);

    if (!hMutex || !hHasMsg || !hHasSpace) {
        std::cout << "Ошибка создания объектов синхронизации.\n";
        Close(hHasSpace);
        Close(hHasMsg);
        Close(hMutex);
        return 1;
    }

    std::vector<HANDLE> readyEvents(senders, nullptr);
    std::vector<HANDLE> procHandles(senders, nullptr);
    std::vector<HANDLE> threadHandles(senders, nullptr);

    for (int i = 0; i < senders; ++i) {
        std::string evName = "Ready_" + std::to_string(i);
        readyEvents[i] = CreateEventA(nullptr, TRUE, FALSE, evName.c_str());

        std::string cmd = "Sender.exe \"" + fileName + "\" " + std::to_string(i);
        std::vector<char> cmdBuf(cmd.begin(), cmd.end());
        cmdBuf.push_back('\0');

        STARTUPINFOA si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (!CreateProcessA(nullptr, cmdBuf.data(), nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE, nullptr, nullptr, &si, &pi)) {
            std::cout << "Не удалось запустить Sender.exe\n";
            for (int j = 0; j <= i; ++j) {
                Close(readyEvents[j]);
                if (j < i) {
                    Close(procHandles[j]);
                    Close(threadHandles[j]);
                }
            }
            Close(hHasSpace);
            Close(hHasMsg);
            Close(hMutex);
            return 1;
        }
        procHandles[i] = pi.hProcess;
        threadHandles[i] = pi.hThread;
    }

    WaitForMultipleObjects(senders, readyEvents.data(), TRUE, INFINITE);
    std::cout << "Все Sender готовы.\n";

    while (true) {
        std::cout << "\n1 - прочитать сообщение\n0 - выход\nКоманда: ";
        int cmd = -1;
        if (!(std::cin >> cmd)) {
            if (std::cin.eof()) {
                break;
            }
            ClearCinLine();
            std::cout << "Введите 1 или 0.\n";
            continue;
        }
        ClearCinLine();

        if (cmd == 0) {
            break;
        }
        if (cmd != 1) {
            std::cout << "Неизвестная команда.\n";
            continue;
        }

        bool printedEmptyWait = false;
        while (true) {
            WaitForSingleObject(hMutex, INFINITE);
            std::string msg;
            int left = 0;
            bool fileOk = false;
            bool readOk = TryReadOneMessage(fileName, msg, left, fileOk);

            if (!fileOk) {
                ReleaseMutex(hMutex);
                std::cout << "Ошибка чтения файла очереди.\n";
                break;
            }

            if (readOk) {
                if (left == 0) {
                    ResetEvent(hHasMsg);
                }
                SetEvent(hHasSpace);
                ReleaseMutex(hMutex);
                std::cout << "Сообщение: " << msg << "\n";
                break;
            }

            ResetEvent(hHasMsg);
            DWORD allExited = WaitForMultipleObjects(static_cast<DWORD>(procHandles.size()), procHandles.data(), TRUE, 0);
            ReleaseMutex(hMutex);

            if (allExited == WAIT_OBJECT_0) {
                std::cout << "Очередь пуста, активных Sender больше нет.\n";
                break;
            }

            if (!printedEmptyWait) {
                std::cout << "Очередь пуста, ждём сообщение...\n";
                printedEmptyWait = true;
            }

            std::vector<HANDLE> waitList = procHandles;
            waitList.push_back(hHasMsg);
            WaitForMultipleObjects(static_cast<DWORD>(waitList.size()), waitList.data(), FALSE, INFINITE);
        }
    }

    for (int i = 0; i < senders; ++i) {
        if (procHandles[i] != nullptr) {
            if (WaitForSingleObject(procHandles[i], 200) == WAIT_TIMEOUT) {
                TerminateProcess(procHandles[i], 0);
                WaitForSingleObject(procHandles[i], INFINITE);
            }
        }
        Close(procHandles[i]);
        Close(threadHandles[i]);
        Close(readyEvents[i]);
    }
    Close(hHasSpace);
    Close(hHasMsg);
    Close(hMutex);
    return 0;
}