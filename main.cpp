#include <windows.h>
#include <winhttp.h>
#include <iostream>
#include <string>
#include <thread>
#include <chrono>
#include <regex>
#include <fstream>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "user32.lib")

// НАСТРОЙКИ
const std::string API_KEY = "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";
const std::string API_HOST = "api.groq.com";
const std::string API_PATH = "/openai/v1/chat/completions";

// Чтение текста из буфера обмена
std::string GetClipboardText() {
    if (!OpenClipboard(NULL)) return "";
    HANDLE hData = GetClipboardData(CF_TEXT);
    if (hData == NULL) { CloseClipboard(); return ""; }
    char* pszText = static_cast<char*>(GlobalLock(hData));
    if (pszText == NULL) { CloseClipboard(); return ""; }
    std::string text(pszText);
    GlobalUnlock(hData);
    CloseClipboard();
    return text;
}

// Отправка запроса в Groq (через WinHTTP)
std::string AskAI(const std::string& question) {
    HINTERNET hSession = WinHttpOpen(L"Mozilla/5.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return "";
    
    std::wstring wHost(API_HOST.begin(), API_HOST.end());
    HINTERNET hConnect = WinHttpConnect(hSession, wHost.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConnect) { WinHttpCloseHandle(hSession); return ""; }

    std::wstring wPath(API_PATH.begin(), API_PATH.end());
    HINTERNET hRequest = WinHttpOpenRequest(hConnect, L"POST", wPath.c_str(), NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    
    // Формируем JSON-запрос
    std::string body = "{\"model\":\"llama-3.3-70b-versatile\",\"messages\":[{\"role\":\"user\",\"content\":\"Реши этот тест. Напиши только правильный ответ, без объяснений: " + question + "\"}]}";
    
    std::wstring wApiKey(API_KEY.begin(), API_KEY.end());
    std::wstring headers = L"Authorization: Bearer " + wApiKey + L"\r\nContent-Type: application/json\r\n";

    WinHttpSendRequest(hRequest, headers.c_str(), -1, (LPVOID)body.c_str(), body.length(), body.length(), 0);
    WinHttpReceiveResponse(hRequest, NULL);

    // Читаем ответ
    std::string response;
    DWORD dwSize = 0;
    do {
        WinHttpQueryDataAvailable(hRequest, &dwSize);
        if (dwSize == 0) break;
        char* pszOutBuffer = new char[dwSize + 1];
        ZeroMemory(pszOutBuffer, dwSize + 1);
        DWORD dwDownloaded = 0;
        WinHttpReadData(hRequest, (LPVOID)pszOutBuffer, dwSize, &dwDownloaded);
        response.append(pszOutBuffer);
        delete[] pszOutBuffer;
    } while (dwSize > 0);

    WinHttpCloseHandle(hRequest);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);

    // Парсим JSON (ищем "content":"...")
    std::regex contentRegex("\"content\":\"(.*?)\"");
    std::smatch match;
    if (std::regex_search(response, match, contentRegex) && match.size() > 1) {
        std::string result = match.str(1);
        // Чистим экранирование
        std::regex esc("\\\\n");
        result = std::regex_replace(result, esc, "\n");
        return result;
    }
    return "";
}

// Ввод текста в активное окно
void TypeText(const std::string& text) {
    for (char c : text) {
        SHORT vk = VkKeyScanA(c);
        if (vk == -1) continue;
        
        BYTE vkCode = LOBYTE(vk);
        BYTE shiftState = HIBYTE(vk);
        
        if (shiftState & 1) keybd_event(VK_SHIFT, 0, 0, 0);
        
        // Для русских букв и спецсимволов нужен Alt+Num или другой метод, 
        // но для простых тестов с латиницей/цифрами хватит и этого
        keybd_event(vkCode, 0, 0, 0);
        keybd_event(vkCode, 0, KEYEVENTF_KEYUP, 0);
        
        if (shiftState & 1) keybd_event(VK_SHIFT, 0, KEYEVENTF_KEYUP, 0);
        
        Sleep(10); // Задержка, чтобы античит или сайт успели обработать
    }
}

int main() {
    std::cout << "[*] Test Solver Active. Copy text (Ctrl+C) to get an answer." << std::endl;
    std::string lastClipboard = "";

    while (true) {
        std::string currentClipboard = GetClipboardText();
        
        // Если текст в буфере изменился и он не пустой
        if (!currentClipboard.empty() && currentClipboard != lastClipboard) {
            lastClipboard = currentClipboard;
            
            std::cout << "[*] Вопрос скопирован. Отправка в ИИ..." << std::endl;
            std::string answer = AskAI(currentClipboard);
            
            if (!answer.empty()) {
                std::cout << "[+] Ответ: " << answer << std::endl;
                std::cout << "[*] Вставляю ответ через 1 секунду. Кликни в поле ввода!" << std::endl;
                Sleep(1000); // Ждем, чтобы ты успел кликнуть в поле ввода теста
                TypeText(answer);
            } else {
                std::cout << "[-] Ошибка ИИ. Проверь интернет или ключ." << std::endl;
            }
        }
        Sleep(500); // Проверка буфера раз в полсекунды
    }
    return 0;
}
