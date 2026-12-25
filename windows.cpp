#include "timer.hpp"
#include "steam.hpp"
#include <windows.h>
#include "cores.hpp"

#include <commdlg.h>
#include <shlobj.h>
Timer timer;
fs::path game, logfile;
HWND status, button;
void show(std::string s) {
  if (s.empty())
    return;
  SetWindowTextA(status, s.c_str());
  SetWindowTextW(button, timer.running ? L"Cancel" : L"Measure 120 days");
}
void pick(HWND w, int id, fs::path &path, const wchar_t *filter) {
  wchar_t buf[MAX_PATH] = {};
  OPENFILENAMEW of{};
  of.lStructSize = sizeof of;
  of.hwndOwner = w;
  of.lpstrFilter = filter;
  of.lpstrFile = buf;
  of.nMaxFile = MAX_PATH;
  of.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
  if (GetOpenFileNameW(&of)) {
    path = buf;
    SetDlgItemTextW(w, id, path.c_str());
  }
}
LRESULT CALLBACK proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
  switch (msg) {
  case WM_CREATE: {
    auto control = [&](int id, int y, const wchar_t *text,
                       bool action = false) {
      HWND h = CreateWindowW(
          action ? L"BUTTON" : L"STATIC", text,
          WS_CHILD | WS_VISIBLE | (action ? WS_TABSTOP : SS_PATHELLIPSIS), 18,
          y, 490, 28, w, (HMENU)(INT_PTR)id, nullptr, nullptr);
      SendMessageW(h, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT),
                   TRUE);
      return h;
    };
    control(1, 16, L"Select stellaris.exe", true);
    wchar_t steam[1024] = {};
    DWORD bytes = sizeof steam;
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath",
                     RRF_RT_REG_SZ, nullptr, steam, &bytes) == ERROR_SUCCESS)
      game = discover(steam);
    control(2, 50,
            game.empty() ? L"Standard launch only. Start Steam first."
                         : game.c_str());
    auto cores = control(
        9, 76, L"One logical CPU per physical core (experimental)", true);
    SendMessageW(cores, BM_SETSTYLE, BS_AUTOCHECKBOX, TRUE);
    EnableWindow(cores, physicalCores() != 0);
    control(3, 106, L"Launch Stellaris", true);
    control(4, 142, L"Select game.log (Tick Monitor required)", true);
    wchar_t docs[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PERSONAL, nullptr, 0, docs)))
      logfile = fs::path(docs) / L"Paradox Interactive/Stellaris/logs/game.log";
    control(5, 172, logfile.c_str());
    button = control(6, 202, L"Measure 120 days", true);
    status = control(7, 234, L"Load a save and pause before measuring.");
    if (SUCCEEDED(
            SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, docs))) {
      timer.history = fs::path(docs) / L"StellarisPerformancePatch/results.csv";
      control(8, 265, L"Open results folder", true);
    }
    SetTimer(w, 1, 50, nullptr);
    return 0;
  }
  case WM_COMMAND:
    switch (LOWORD(wp)) {
    case 1:
      pick(w, 2, game, L"Stellaris\0stellaris.exe\0");
      break;
    case 3: {
      if (timer.running) {
        show("Cancel the measurement first");
        break;
      }
      if (_wcsicmp(game.filename().c_str(), L"stellaris.exe")) {
        show("Select stellaris.exe");
        break;
      }
      STARTUPINFOW si{};
      si.cb = sizeof si;
      PROCESS_INFORMATION pi{};
      bool limit = IsDlgButtonChecked(w, 9) == BST_CHECKED;
      auto mask = physicalCores();
      if (limit && !mask) {
        show("No usable SMT pairs.");
        break;
      }
      if (CreateProcessW(game.c_str(), nullptr, nullptr, nullptr, FALSE, 0,
                         nullptr, game.parent_path().c_str(), &si, &pi)) {
        bool ok = !limit || SetProcessAffinityMask(pi.hProcess, mask);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        timer.requested = !ok     ? "unverified"
                          : limit ? "standard+cores"
                                  : "standard";
        show(ok ? "Launch requested. Load a save and pause."
                : "Launched, but CPU affinity failed.");
      } else
        show("Launch failed: " + std::to_string(GetLastError()));
      break;
    }
    case 4:
      pick(w, 5, logfile, L"Stellaris log\0game.log\0");
      break;
    case 6:
      show(timer.running ? timer.stop("Stopped") : timer.begin(logfile));
      break;
    case 8: {
      std::error_code ec;
      auto dir = timer.history.parent_path();
      fs::create_directories(dir, ec);
      if (ec || reinterpret_cast<INT_PTR>(ShellExecuteW(
                    w, L"open", dir.c_str(), nullptr, nullptr, SW_SHOW)) <= 32)
        show("Cannot open results folder");
      break;
    }
    }
    return 0;
  case WM_TIMER:
    show(timer.tick());
    return 0;
  case WM_DESTROY:
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProcW(w, msg, wp, lp);
}
int WINAPI wWinMain(HINSTANCE app, HINSTANCE, PWSTR, int n) {
  WNDCLASSW wc{};
  wc.hInstance = app;
  wc.lpfnWndProc = proc;
  wc.lpszClassName = L"SPP";
  wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
  wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
  if (!RegisterClassW(&wc))
    return 1;
  auto w = CreateWindowW(
      L"SPP", L"Stellaris Performance Patch | Windows benchmark",
      WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT,
      CW_USEDEFAULT, 545, 350, nullptr, nullptr, app, nullptr);
  if (!w)
    return 2;
  ShowWindow(w, n);
  MSG m{};
  while (GetMessageW(&m, nullptr, 0, 0) > 0) {
    if (!IsDialogMessageW(w, &m)) {
      TranslateMessage(&m);
      DispatchMessageW(&m);
    }
  }
  return 0;
}
