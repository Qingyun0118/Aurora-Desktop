#pragma once
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace TrayIcons {
namespace Proxy {

constexpr DWORD kTrayMagic = 0x34753423u;

// Wire format marshaled by shell32!Shell_NotifyIconW into WM_COPYDATA(dwData=1).
// Handles remain 32-bit values on the wire even on 64-bit Windows.
#pragma pack(push, 1)
struct NidWire {
    DWORD cbSize;
    DWORD hWnd;
    UINT  uID;
    UINT  uFlags;
    UINT  uCallbackMessage;
    DWORD hIcon;
    WCHAR szTip[128];
    DWORD dwState;
    DWORD dwStateMask;
    WCHAR szInfo[256];
    UINT  uTimeoutOrVersion;
    WCHAR szInfoTitle[64];
    DWORD dwInfoFlags;
    GUID  guidItem;
    DWORD hBalloonIcon;
};

struct ShellTrayData {
    DWORD magic;
    DWORD message;
    NidWire nid;
};

struct RectQueryWire {
    DWORD magic;
    DWORD message; // 1 = MAKELONG(left, top), 2 = MAKELONG(width, height)
    DWORD cbSize;
    DWORD padding;
    DWORD hWnd;
    UINT  uID;
    GUID  guidItem;
};
#pragma pack(pop)

struct Entry {
    HWND hwnd = nullptr;
    UINT uID = 0;
    UINT callbackMsg = 0;
    UINT version = 0;
    bool hasGuid = false;
    GUID guid{};
    bool hidden = false;
    bool elevated = false;
    DWORD pid = 0;
    wstring exePath;
    wstring tip;
    vector<BYTE> bgra;
    UINT iconW = 0, iconH = 0;

    bool directCapable() const {
        return hwnd != nullptr && callbackMsg != 0 && !elevated;
    }
};

struct Anchor {
    HWND hwnd = nullptr;
    UINT uID = 0;
    bool hasGuid = false;
    GUID guid{};
    RECT rect{};
};

inline bool isElevatedPid(DWORD pid) {
    if (!pid) return true;
    Handle proc(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
    if (!proc) return true;
    Handle tok;
    if (!OpenProcessToken(proc, TOKEN_QUERY, &tok.h)) return true;
    DWORD len = 0;
    GetTokenInformation(tok, TokenIntegrityLevel, nullptr, 0, &len);
    if (!len) return false;
    vector<BYTE> buf(len);
    if (!GetTokenInformation(tok, TokenIntegrityLevel, buf.data(), len, &len)) return false;
    auto* label = reinterpret_cast<TOKEN_MANDATORY_LABEL*>(buf.data());
    DWORD count = *GetSidSubAuthorityCount(label->Label.Sid);
    if (!count) return false;
    DWORD rid = *GetSidSubAuthority(label->Label.Sid, count - 1);
    return rid >= SECURITY_MANDATORY_HIGH_RID;
}

inline bool captureHicon(IWICImagingFactory* factory, HICON hIcon, vector<BYTE>& out, UINT& w, UINT& h) {
    if (!factory || !hIcon) return false;
    Com<IWICBitmap> bmp;
    if (FAILED(factory->CreateBitmapFromHICON(hIcon, bmp.put())) || !bmp) return false;
    UINT bw = 0, bh = 0;
    if (FAILED(bmp->GetSize(&bw, &bh)) || !bw || !bh || bw > 256 || bh > 256) return false;
    Com<IWICFormatConverter> conv;
    if (FAILED(factory->CreateFormatConverter(conv.put())) ||
        FAILED(conv->Initialize(bmp, GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone,
                                nullptr, 0, WICBitmapPaletteTypeCustom)))
        return false;
    vector<BYTE> pixels(size_t(bw) * bh * 4);
    if (FAILED(conv->CopyPixels(nullptr, bw * 4, DWORD(pixels.size()), pixels.data()))) return false;
    out = move(pixels);
    w = bw;
    h = bh;
    return true;
}

inline bool sameGuid(const GUID& a, const GUID& b) {
    return IsEqualGUID(a, b) != FALSE;
}

inline bool zeroGuid(const GUID& g) {
    static const GUID kZero{};
    return IsEqualGUID(g, kZero) != FALSE;
}

// Pure parser/mutator so unit tests can exercise wire handling without a live window.
inline bool applyWirePacket(std::map<std::pair<HWND, UINT>, Entry>& table,
                            const void* data, DWORD cbData,
                            IWICImagingFactory* factory = nullptr,
                            bool probeProcess = true) {
    if (!data || cbData < offsetof(ShellTrayData, nid) + offsetof(NidWire, szTip)) return false;
    auto* hdr = reinterpret_cast<const ShellTrayData*>(data);
    if (hdr->magic != kTrayMagic) return false;
    HWND target = reinterpret_cast<HWND>(static_cast<uintptr_t>(hdr->nid.hWnd));
    UINT uid = hdr->nid.uID;
    if (!target) return false;

    auto key = std::make_pair(target, uid);
    if (hdr->message == NIM_DELETE) {
        return table.erase(key) > 0;
    }
    if (hdr->message != NIM_ADD && hdr->message != NIM_MODIFY && hdr->message != NIM_SETVERSION) {
        return false;
    }

    bool existed = table.find(key) != table.end();
    auto& entry = table[key];
    entry.hwnd = target;
    entry.uID = uid;
    if (hdr->message == NIM_ADD && !existed) entry.version = 0;

    UINT flags = hdr->nid.uFlags;
    if (flags & NIF_MESSAGE) entry.callbackMsg = hdr->nid.uCallbackMessage;

    if ((flags & NIF_ICON) && factory) {
        HICON hIcon = reinterpret_cast<HICON>(static_cast<uintptr_t>(hdr->nid.hIcon));
        if (hIcon) captureHicon(factory, hIcon, entry.bgra, entry.iconW, entry.iconH);
    }

    if ((flags & NIF_TIP) && cbData >= offsetof(ShellTrayData, nid) + offsetof(NidWire, szTip) + sizeof(WCHAR)) {
        size_t avail = cbData - (offsetof(ShellTrayData, nid) + offsetof(NidWire, szTip));
        size_t chars = min<size_t>(128, avail / sizeof(WCHAR));
        wchar_t buf[129]{};
        wcsncpy(buf, hdr->nid.szTip, chars);
        entry.tip = buf;
    }

    if ((flags & NIF_STATE) && cbData >= offsetof(ShellTrayData, nid) + offsetof(NidWire, dwStateMask) + sizeof(DWORD)) {
        if (hdr->nid.dwStateMask & NIS_HIDDEN) entry.hidden = (hdr->nid.dwState & NIS_HIDDEN) != 0;
    }

    if (cbData >= offsetof(ShellTrayData, nid) + offsetof(NidWire, uTimeoutOrVersion) + sizeof(UINT)) {
        if (hdr->message == NIM_SETVERSION) {
            entry.version = hdr->nid.uTimeoutOrVersion;
        } else if (!(flags & NIF_INFO) &&
                   (hdr->nid.uTimeoutOrVersion == NOTIFYICON_VERSION ||
                    hdr->nid.uTimeoutOrVersion == NOTIFYICON_VERSION_4)) {
            entry.version = hdr->nid.uTimeoutOrVersion;
        }
    }
    if ((flags & NIF_SHOWTIP) && entry.version < NOTIFYICON_VERSION_4) {
        entry.version = NOTIFYICON_VERSION_4;
    }

    if ((flags & NIF_GUID) && cbData >= offsetof(ShellTrayData, nid) + offsetof(NidWire, guidItem) + sizeof(GUID)) {
        if (!zeroGuid(hdr->nid.guidItem)) {
            entry.hasGuid = true;
            entry.guid = hdr->nid.guidItem;
        }
    }

    if (probeProcess && entry.pid == 0 && IsWindow(target)) {
        entry.pid = processOf(target);
        if (entry.pid) {
            entry.exePath = lower(processPath(target));
            entry.elevated = isElevatedPid(entry.pid);
        }
    }
    return true;
}

inline bool encodeRectQuery(const vector<Anchor>& anchors, const RectQueryWire& q, LRESULT& out) {
    if (q.magic != kTrayMagic || (q.message != 1 && q.message != 2)) return false;
    HWND target = reinterpret_cast<HWND>(static_cast<uintptr_t>(q.hWnd));
    bool byGuid = !zeroGuid(q.guidItem);
    for (const auto& a : anchors) {
        bool hit = (byGuid && a.hasGuid && sameGuid(a.guid, q.guidItem)) ||
                   (target && a.hwnd == target && a.uID == q.uID);
        if (!hit || IsRectEmpty(&a.rect)) continue;
        if (q.message == 1) {
            out = LRESULT(MAKELONG(WORD(a.rect.left), WORD(a.rect.top)));
            return true;
        }
        out = LRESULT(MAKELONG(WORD(a.rect.right - a.rect.left), WORD(a.rect.bottom - a.rect.top)));
        return true;
    }
    return false;
}

inline bool dispatchDirect(const Entry& e, POINT screenPt, bool right, bool doubleClick) {
    if (!e.directCapable() || !IsWindow(e.hwnd)) return false;
    if (e.pid) AllowSetForegroundWindow(e.pid);
    if (e.version >= 4) {
        WPARAM pt = MAKEWPARAM(WORD(screenPt.x), WORD(screenPt.y));
        if (right) {
            bool ok = PostMessageW(e.hwnd, e.callbackMsg, pt, MAKELPARAM(WM_RBUTTONDOWN, e.uID)) != 0;
            ok = PostMessageW(e.hwnd, e.callbackMsg, pt, MAKELPARAM(WM_RBUTTONUP, e.uID)) != 0 && ok;
            PostMessageW(e.hwnd, e.callbackMsg, pt, MAKELPARAM(WM_CONTEXTMENU, e.uID));
            return ok;
        }
        if (doubleClick) {
            bool ok = PostMessageW(e.hwnd, e.callbackMsg, pt, MAKELPARAM(WM_LBUTTONDBLCLK, e.uID)) != 0;
            PostMessageW(e.hwnd, e.callbackMsg, pt, MAKELPARAM(WM_LBUTTONUP, e.uID));
            return ok;
        }
        bool ok = PostMessageW(e.hwnd, e.callbackMsg, pt, MAKELPARAM(WM_LBUTTONDOWN, e.uID)) != 0;
        ok = PostMessageW(e.hwnd, e.callbackMsg, pt, MAKELPARAM(WM_LBUTTONUP, e.uID)) != 0 && ok;
        PostMessageW(e.hwnd, e.callbackMsg, pt, MAKELPARAM(NIN_SELECT, e.uID));
        return ok;
    }

    if (right) {
        bool ok = PostMessageW(e.hwnd, e.callbackMsg, e.uID, WM_RBUTTONDOWN) != 0;
        ok = PostMessageW(e.hwnd, e.callbackMsg, e.uID, WM_RBUTTONUP) != 0 && ok;
        if (e.version >= 3) PostMessageW(e.hwnd, e.callbackMsg, e.uID, WM_CONTEXTMENU);
        return ok;
    }
    if (doubleClick) {
        bool ok = PostMessageW(e.hwnd, e.callbackMsg, e.uID, WM_LBUTTONDBLCLK) != 0;
        PostMessageW(e.hwnd, e.callbackMsg, e.uID, WM_LBUTTONUP);
        return ok;
    }
    bool ok = PostMessageW(e.hwnd, e.callbackMsg, e.uID, WM_LBUTTONDOWN) != 0;
    ok = PostMessageW(e.hwnd, e.callbackMsg, e.uID, WM_LBUTTONUP) != 0 && ok;
    return ok;
}

// Re-marshal shell32!SHAppBarMessage WM_COPYDATA (dwData=0) so shared memory
// handles targeted at Aurora's proxy Shell_TrayWnd are copied cleanly into
// Explorer's process and back to the caller.
inline bool forwardAppBarCopyData(const COPYDATASTRUCT& cds, WPARAM wp, DWORD selfPid,
                                  DWORD targetPid,
                                  const std::function<LRESULT(UINT, WPARAM, LPARAM)>& forward,
                                  LRESULT& outResult,
                                  bool forceRemarshal = false) {
    if (cds.dwData != 0 || !cds.lpData || cds.cbData != sizeof(AppBarMsgWire) || !targetPid) return false;
    AppBarMsgWire in{};
    std::memcpy(&in, cds.lpData, sizeof(in));
    AppBarMsgWire fwd = in;
    fwd.dwTargetProcessId = targetPid;

    if (!in.hSharedMemory || (!forceRemarshal && in.dwTargetProcessId == targetPid)) {
        COPYDATASTRUCT fwdCds{0, sizeof(fwd), &fwd};
        outResult = forward(WM_COPYDATA, wp, reinterpret_cast<LPARAM>(&fwdCds));
        return true;
    }

    const auto& sh = shShared();
    if (!sh.ok()) return false;
    DWORD srcPid = in.dwTargetProcessId ? in.dwTargetProcessId : selfPid;
    void* srcPtr = sh.lock(in.hSharedMemory, srcPid);
    if (!srcPtr) {
        outResult = 0;
        return true;
    }
    HANDLE dstMem = sh.alloc(srcPtr, sizeof(AppBarDataWire), targetPid);
    if (!dstMem) {
        sh.unlock(srcPtr);
        outResult = 0;
        return true;
    }
    fwd.hSharedMemory = dstMem;
    COPYDATASTRUCT fwdCds{0, sizeof(fwd), &fwd};
    LRESULT res = forward(WM_COPYDATA, wp, reinterpret_cast<LPARAM>(&fwdCds));
    if (void* dstPtr = sh.lock(dstMem, targetPid)) {
        std::memcpy(srcPtr, dstPtr, sizeof(AppBarDataWire));
        sh.unlock(dstPtr);
    } else {
        res = 0;
    }
    sh.free(dstMem, targetPid);
    sh.unlock(srcPtr);
    outResult = res;
    return true;
}

class Host {
public:
    static constexpr UINT kMsgStop = WM_APP + 201;
    static constexpr UINT kMsgReassert = WM_APP + 202;
    static constexpr UINT kMsgEnsureTopmost = WM_APP + 203;

    std::atomic<int> bypassRectOverride{0};
    std::atomic<bool> overrideEnabled{false};

    HWND hwnd() const { return hwnd_.load(); }

    bool start(HANDLE wakeEvent) {
        if (thread_) return true;
        wake_ = wakeEvent;
        HWND real = tray();
        knownExplorerTray_.store(real);
        knownExplorerPid_.store(real ? processOf(real) : 0);
        ready_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!ready_) return false;
        thread_ = CreateThread(nullptr, 0, &Host::threadEntry, this, 0, &threadId_);
        if (!thread_) {
            CloseHandle(ready_);
            ready_ = nullptr;
            return false;
        }
        WaitForSingleObject(ready_, 2500);
        CloseHandle(ready_);
        ready_ = nullptr;
        return hwnd_.load() != nullptr;
    }

    void stop() {
        if (!thread_) return;
        HWND w = hwnd_.load();
        if (w) PostMessageW(w, kMsgStop, 0, 0);
        else if (threadId_) PostThreadMessageW(threadId_, WM_QUIT, 0, 0);
        WaitForSingleObject(thread_, 1500);
        CloseHandle(thread_);
        thread_ = nullptr;
        threadId_ = 0;
        hwnd_.store(nullptr);
        AcquireSRWLockExclusive(&lock_);
        entries_.clear();
        anchors_.clear();
        ReleaseSRWLockExclusive(&lock_);
    }

    void explorerRestarted() {
        HWND real = tray();
        knownExplorerTray_.store(real);
        knownExplorerPid_.store(real ? processOf(real) : 0);
        AcquireSRWLockExclusive(&lock_);
        entries_.clear();
        ReleaseSRWLockExclusive(&lock_);
        HWND w = hwnd_.load();
        if (w) PostMessageW(w, kMsgReassert, 0, 0);
    }

    void ensureTopmost(bool allowRebroadcast) {
        HWND w = hwnd_.load();
        if (!w) return;
        if (FindWindowW(L"Shell_TrayWnd", nullptr) == w && initialBroadcastDone_.load()) return;
        PostMessageW(w, kMsgEnsureTopmost, allowRebroadcast ? 1 : 0, 0);
    }

    bool ignoreSelfBroadcast() const {
        HWND current = tray();
        DWORD pid = current ? processOf(current) : 0;
        HWND known = knownExplorerTray_.load();
        DWORD knownPid = knownExplorerPid_.load();
        return current != nullptr && known != nullptr && current == known && pid == knownPid;
    }

    vector<Entry> snapshot() {
        vector<Entry> out;
        AcquireSRWLockExclusive(&lock_);
        for (auto it = entries_.begin(); it != entries_.end();) {
            if (!IsWindow(it->first.first)) {
                it = entries_.erase(it);
                continue;
            }
            if (!it->second.hidden) out.push_back(it->second);
            ++it;
        }
        ReleaseSRWLockExclusive(&lock_);
        return out;
    }

    void setAnchors(vector<Anchor> anchors) {
        AcquireSRWLockExclusive(&lock_);
        anchors_ = move(anchors);
        ReleaseSRWLockExclusive(&lock_);
    }

private:
    SRWLOCK lock_ = SRWLOCK_INIT;
    std::map<std::pair<HWND, UINT>, Entry> entries_;
    vector<Anchor> anchors_;
    HANDLE thread_ = nullptr;
    HANDLE ready_ = nullptr;
    HANDLE wake_ = nullptr;
    DWORD threadId_ = 0;
    std::atomic<HWND> hwnd_{nullptr};
    HWND notifyChild_ = nullptr;
    Com<IWICImagingFactory> wicLocal_;
    std::atomic<HWND> knownExplorerTray_{nullptr};
    std::atomic<DWORD> knownExplorerPid_{0};
    std::atomic<bool> initialBroadcastDone_{false};
    ULONGLONG lastBroadcastAt_ = 0;

    static Host* activeInstance_;

    struct BroadcastCtx {
        UINT msg;
        DWORD selfPid;
        DWORD shellPid;
    };

    static BOOL CALLBACK broadcastEnum(HWND w, LPARAM lp) {
        auto* ctx = reinterpret_cast<const BroadcastCtx*>(lp);
        DWORD pid = processOf(w);
        if (!pid || pid == ctx->selfPid || (ctx->shellPid && pid == ctx->shellPid)) return TRUE;
        SendNotifyMessageW(w, ctx->msg, 0, 0);
        return TRUE;
    }

    void broadcastTaskbarCreated(bool force = false) {
        ULONGLONG now = GetTickCount64();
        if (!force && lastBroadcastAt_ && now - lastBroadcastAt_ < 4000) return;
        HWND real = tray();
        if (!real) return;
        DWORD shellPid = processOf(real);
        knownExplorerTray_.store(real);
        knownExplorerPid_.store(shellPid);
        UINT msg = RegisterWindowMessageW(L"TaskbarCreated");
        if (!msg) return;
        lastBroadcastAt_ = now;
        initialBroadcastDone_.store(true);
        // Notify third-party tray apps only; never disturb Explorer or Aurora itself.
        BroadcastCtx ctx{msg, GetCurrentProcessId(), shellPid};
        EnumWindows(&Host::broadcastEnum, LPARAM(&ctx));
    }

    LRESULT forwardToExplorer(UINT msg, WPARAM wp, LPARAM lp) {
        HWND real = tray();
        if (!real || !IsWindow(real)) return 0;
        DWORD_PTR res = 0;
        if (SendMessageTimeoutW(real, msg, wp, lp, SMTO_ABORTIFHUNG, 1200, &res)) return LRESULT(res);
        return 0;
    }

    LRESULT handleMessage(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == kMsgStop) {
            DestroyWindow(w);
            return 0;
        }
        if (msg == kMsgReassert) {
            SetWindowPos(w, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            if (FindWindowW(L"Shell_TrayWnd", nullptr) == w) broadcastTaskbarCreated(true);
            else initialBroadcastDone_.store(false);
            return 0;
        }
        if (msg == kMsgEnsureTopmost) {
            HWND real = tray();
            if (real && !IsWindowVisible(real)) {
                bool wasFirst = FindWindowW(L"Shell_TrayWnd", nullptr) == w;
                if (!wasFirst) {
                    SetWindowPos(w, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                }
                if (FindWindowW(L"Shell_TrayWnd", nullptr) == w &&
                    ((!wasFirst && wp != 0) || !initialBroadcastDone_.load())) {
                    broadcastTaskbarCreated(false);
                }
            }
            return 0;
        }
        if (msg == WM_COPYDATA) {
            auto* cds = reinterpret_cast<COPYDATASTRUCT*>(lp);
            if (cds && cds->dwData == 0 && cds->lpData && cds->cbData == sizeof(AppBarMsgWire)) {
                HWND real = tray();
                DWORD targetPid = real ? processOf(real) : 0;
                LRESULT appBarResult = 0;
                if (forwardAppBarCopyData(*cds, wp, GetCurrentProcessId(), targetPid,
                        [this](UINT m, WPARAM wParam, LPARAM lParam) {
                            return forwardToExplorer(m, wParam, lParam);
                        },
                        appBarResult)) {
                    return appBarResult;
                }
            }
            if (cds && cds->dwData == 1 && cds->lpData && cds->cbData > 0) {
                AcquireSRWLockExclusive(&lock_);
                bool changed = applyWirePacket(entries_, cds->lpData, cds->cbData, wicLocal_.p, true);
                ReleaseSRWLockExclusive(&lock_);
                if (changed && wake_) SetEvent(wake_);
                return forwardToExplorer(msg, wp, lp);
            }
            if (cds && cds->dwData == 3 && cds->lpData && cds->cbData == sizeof(RectQueryWire) &&
                overrideEnabled.load() && bypassRectOverride.load() == 0) {
                auto* q = reinterpret_cast<const RectQueryWire*>(cds->lpData);
                LRESULT overridden = 0;
                AcquireSRWLockShared(&lock_);
                bool hit = encodeRectQuery(anchors_, *q, overridden);
                ReleaseSRWLockShared(&lock_);
                if (hit) return overridden;
            }
            return forwardToExplorer(msg, wp, lp);
        }
        if (msg == WM_DESTROY) {
            notifyChild_ = nullptr;
            PostQuitMessage(0);
            return 0;
        }
        if (msg >= WM_USER) return forwardToExplorer(msg, wp, lp);
        return DefWindowProcW(w, msg, wp, lp);
    }

    static LRESULT CALLBACK wndProc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
        if (activeInstance_) return activeInstance_->handleMessage(w, msg, wp, lp);
        return DefWindowProcW(w, msg, wp, lp);
    }

    void run() {
        if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED))) {
            if (ready_) SetEvent(ready_);
            return;
        }
        CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(wicLocal_.put()));

        HINSTANCE inst = GetModuleHandleW(nullptr);
        WNDCLASSEXW wc{sizeof(wc)};
        wc.lpfnWndProc = &Host::wndProc;
        wc.hInstance = inst;
        wc.lpszClassName = L"Shell_TrayWnd";
        bool regMain = RegisterClassExW(&wc) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;

        WNDCLASSEXW wcChild{sizeof(wcChild)};
        wcChild.lpfnWndProc = DefWindowProcW;
        wcChild.hInstance = inst;
        wcChild.lpszClassName = L"TrayNotifyWnd";
        bool regChild = RegisterClassExW(&wcChild) != 0 || GetLastError() == ERROR_CLASS_ALREADY_EXISTS;

        activeInstance_ = this;
        HWND created = nullptr;
        if (regMain) {
            created = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                                      L"Shell_TrayWnd", L"", WS_POPUP, 0, 0, 0, 0,
                                      nullptr, nullptr, inst, nullptr);
        }
        hwnd_.store(created);
        if (created) {
            if (regChild) {
                notifyChild_ = CreateWindowExW(0, L"TrayNotifyWnd", L"", WS_CHILD, 0, 0, 0, 0,
                                               created, nullptr, inst, nullptr);
            }
            CHANGEFILTERSTRUCT cfs{sizeof(cfs)};
            ChangeWindowMessageFilterEx(created, WM_COPYDATA, MSGFLT_ALLOW, &cfs);
            SetWindowPos(created, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }
        if (ready_) SetEvent(ready_);

        if (created) {
            if (FindWindowW(L"Shell_TrayWnd", nullptr) == created) broadcastTaskbarCreated(true);
            MSG msg{};
            while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
        }

        if (notifyChild_ && IsWindow(notifyChild_)) {
            DestroyWindow(notifyChild_);
        }
        notifyChild_ = nullptr;
        hwnd_.store(nullptr);
        initialBroadcastDone_.store(false);
        activeInstance_ = nullptr;
        UnregisterClassW(L"TrayNotifyWnd", inst);
        UnregisterClassW(L"Shell_TrayWnd", inst);
        wicLocal_.reset();
        CoUninitialize();
    }

    static DWORD WINAPI threadEntry(void* p) {
        static_cast<Host*>(p)->run();
        return 0;
    }
};

inline Host* Host::activeInstance_ = nullptr;

} // namespace Proxy
} // namespace TrayIcons
