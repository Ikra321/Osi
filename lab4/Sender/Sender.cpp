#define _CRT_SECURE_NO_WARNINGS
#include <windows.h>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <string>

const int MaxLen = 20;
const int RecordSize = MaxLen + 1;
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

enum class WriteStatus {
    Written,
    Full,
    Error
};

WriteStatus TryWriteOneMessage(const std::string& fileName, const std::string& msg, bool& nowFull) { //записывает одно сообщение в файл, проверяет стала ли очередь полностью заполненной
    nowFull = false;
    std::fstream file(fileName, std::ios::binary | std::ios::in | std::ios::out);
    if (!file.is_open()) {
        return WriteStatus::Error;
    }
    Header h{};
    file.read(reinterpret_cast<char*>(&h), sizeof(h));
    if (!file.good() || h.capacity <= 0 || h.count < 0 || h.count > h.capacity) {
        return WriteStatus::Error;
    }
    if (h.count == h.capacity) {
        return WriteStatus::Full;
    }

    char msgBuf[RecordSize]{};
    std::strncpy(msgBuf, msg.c_str(), MaxLen);
    msgBuf[MaxLen] = '\0';

    std::streamoff pos = sizeof(Header) + static_cast<std::streamoff>(h.tail) * RecordSize; //высчитывание позициии, чтобы знгать куда именно записать сообщение, streamoff тип данных специально для хранения позиции
    file.seekp(pos, std::ios::beg);
    file.write(msgBuf, RecordSize);

    h.tail = (h.tail + 1) % h.capacity; //когда хвост достигает копасити, остаток ноль и замкнули кольцо
    h.count += 1;
    nowFull = (h.count == h.capacity);

    file.seekp(0, std::ios::beg);
    file.write(reinterpret_cast<const char*>(&h), sizeof(h));
    file.flush(); //так как у нас несколько процессов,. то нельзя типа терять время, поэтому мы принудительно из внутреннего буфера записываенм в файл
    return file.good() ? WriteStatus::Written : WriteStatus::Error;
}

int main(int argc, char* argv[]) {
    SetConsoleCP(1251);
    SetConsoleOutputCP(1251);
    setlocale(LC_ALL, "Russian");

    if (argc < 3) {
        return 1;
    }

    std::string fileName = argv[1];
    int id = std::atoi(argv[2]); //переводим номер процесса в целое число

    HANDLE hMutex = OpenMutexA(MUTEX_ALL_ACCESS, FALSE, MutexName); //не наследуется дочерними процессами (он и сам дочерний хаха)
    HANDLE hHasMsg = OpenEventA(EVENT_ALL_ACCESS, FALSE, HasMsgEvent);
    HANDLE hHasSpace = OpenEventA(EVENT_ALL_ACCESS, FALSE, HasSpaceEvent);
    std::string readyName = "Ready_" + std::to_string(id);
    HANDLE hReady = OpenEventA(EVENT_ALL_ACCESS, FALSE, readyName.c_str());

    if (!hMutex || !hHasMsg || !hHasSpace || !hReady) {
        if (hReady) CloseHandle(hReady);
        if (hHasSpace) CloseHandle(hHasSpace);
        if (hHasMsg) CloseHandle(hHasMsg);
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }

    SetEvent(hReady);
    std::cout << "Sender " << id << " готов.\n";

    while (true) {
        std::cout << "\n1 - отправить сообщение\n0 - выход\nКоманда: ";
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

        std::string msg;
        std::cout << "Сообщение (до 20 символов): ";
        if (!std::getline(std::cin, msg)) {
            break;
        }
        if (msg.size() > MaxLen) {
            std::cout << "Слишком длинное сообщение.\n";
            continue;
        }

        bool printedFullWait = false;
        while (true) {
            WaitForSingleObject(hMutex, INFINITE);
            bool nowFull = false;
            WriteStatus status = TryWriteOneMessage(fileName, msg, nowFull);

            if (status == WriteStatus::Written) {
                SetEvent(hHasMsg);
                if (nowFull) {
                    ResetEvent(hHasSpace);
                }
                ReleaseMutex(hMutex);
                std::cout << "Отправлено.\n";
                break;
            }

            if (status == WriteStatus::Error) {
                ReleaseMutex(hMutex);
                std::cout << "Ошибка записи в файл.\n";
                break;
            }

            ResetEvent(hHasSpace);
            ReleaseMutex(hMutex);

            if (!printedFullWait) {
                std::cout << "Очередь полна, ждём место...\n";
                printedFullWait = true;
            }
            WaitForSingleObject(hHasSpace, INFINITE);
        }
    }

    CloseHandle(hReady);
    CloseHandle(hHasSpace);
    CloseHandle(hHasMsg);
    CloseHandle(hMutex);
    return 0;
}