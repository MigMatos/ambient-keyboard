#include "Pipe.hpp"

#include <Windows.h>
#include <sddl.h>
#include <chrono>
#include <thread>
#include <vector>

namespace ambient::k500 {

namespace {

class Handle {
public:
    explicit Handle(HANDLE handle) : m_handle(handle) {}
    ~Handle() {
        if (m_handle && m_handle != INVALID_HANDLE_VALUE) {
            CloseHandle(m_handle);
        }
    }
    Handle(Handle const&) = delete;
    Handle& operator=(Handle const&) = delete;

    HANDLE get() const {
        return m_handle;
    }
    bool valid() const {
        return m_handle && m_handle != INVALID_HANDLE_VALUE;
    }

private:
    HANDLE m_handle;
};

std::wstring widen(std::string const& text) {
    std::wstring out(text.size(), L'\0');
    auto size = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), static_cast<int>(out.size()));
    out.resize(size > 0 ? size : 0);
    return out;
}

bool writeAll(HANDLE pipe, void const* data, DWORD size) {
    auto bytes = static_cast<char const*>(data);
    while (size > 0) {
        DWORD written = 0;
        if (!WriteFile(pipe, bytes, size, &written, nullptr) || written == 0) {
            return false;
        }
        bytes += written;
        size -= written;
    }
    return true;
}

bool readAll(HANDLE pipe, void* data, DWORD size) {
    auto bytes = static_cast<char*>(data);
    while (size > 0) {
        DWORD read = 0;
        if (!ReadFile(pipe, bytes, size, &read, nullptr) || read == 0) {
            return false;
        }
        bytes += read;
        size -= read;
    }
    return true;
}

HANDLE openPipe(std::wstring const& path) {
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (true) {
        auto handle = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (handle != INVALID_HANDLE_VALUE) {
            return handle;
        }
        if (GetLastError() != ERROR_PIPE_BUSY || std::chrono::steady_clock::now() > deadline) {
            return INVALID_HANDLE_VALUE;
        }
        WaitNamedPipeW(path.c_str(), 200);
    }
}

}

std::string defaultPipeName() {
    HANDLE raw = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &raw)) {
        return {};
    }
    Handle token(raw);
    DWORD size = 0;
    GetTokenInformation(token.get(), TokenUser, nullptr, 0, &size);
    std::vector<uint8_t> buffer(size);
    if (!GetTokenInformation(token.get(), TokenUser, buffer.data(), size, &size)) {
        return {};
    }
    LPSTR sid = nullptr;
    if (!ConvertSidToStringSidA(reinterpret_cast<TOKEN_USER*>(buffer.data())->User.Sid, &sid)) {
        return {};
    }
    std::string name = std::string("K500Studio-") + sid;
    LocalFree(sid);
    return name;
}

geode::Result<matjson::Value> request(std::string const& pipe, matjson::Value const& message) {
    Handle handle(openPipe(widen("\\\\.\\pipe\\" + pipe)));
    if (!handle.valid()) {
        return geode::Err("K500 Studio no está abierto");
    }
    auto body = message.dump(matjson::NO_INDENTATION);
    auto length = static_cast<uint32_t>(body.size());
    if (!writeAll(handle.get(), &length, 4) || !writeAll(handle.get(), body.data(), length)) {
        return geode::Err("No se pudo enviar la petición");
    }
    uint32_t replySize = 0;
    if (!readAll(handle.get(), &replySize, 4) || replySize == 0 || replySize > 8 * 1024 * 1024) {
        return geode::Err("Respuesta inválida del motor");
    }
    std::string reply(replySize, '\0');
    if (!readAll(handle.get(), reply.data(), replySize)) {
        return geode::Err("Respuesta incompleta del motor");
    }
    uint8_t ack = 1;
    writeAll(handle.get(), &ack, 1);

    auto parsed = matjson::parse(reply);
    if (!parsed) {
        return geode::Err("JSON inválido del motor");
    }
    auto value = std::move(parsed).unwrap();
    if (!value["ok"].asBool().unwrapOr(false)) {
        return geode::Err(value["error"].asString().unwrapOr("Error del motor"));
    }
    return geode::Ok(value["result"]);
}

}
