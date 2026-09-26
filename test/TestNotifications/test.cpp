#include "stdafx.h"
#include "WeaselTrayIcon.h"
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <thread>

CAppModule _Module;

using weasel::OperationNotice;

void Check(bool ok, const char* message) {
  if (!ok) throw std::runtime_error(message);
  std::cout << "PASS " << message << '\n';
}

class CapturingTray : public WeaselTrayIcon {
 public:
  explicit CapturingTray(weasel::UI& ui) : WeaselTrayIcon(ui) {}
  std::vector<OperationNotice> received;
  DWORD notification_thread = 0;
  WeaselTrayIconState refreshed;
 protected:
  void Refresh(const WeaselTrayIconState& state) override { refreshed = state; }
  void ShowOperationNotification(OperationNotice notice) override {
    received.push_back(notice);
    notification_thread = GetCurrentThreadId();
  }
};

void QueueTest() {
  const auto window = CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0,
                                      HWND_MESSAGE, nullptr, GetModuleHandle(nullptr), nullptr);
  Check(window != nullptr, "message-only test window is available without desktop interaction");
  weasel::UI ui;
  CapturingTray tray(ui);
  tray.SetTargetWnd(window);
  ui.status().disabled = true;
  tray.RequestRefresh();
  tray.ApplyRefresh();
  Check(tray.received.empty(), "entering maintenance produces no misleading notification");
  std::thread worker([&] {
    tray.RequestRefresh();
    ui.status().disabled = false;
    tray.RequestRefresh();
    tray.RequestNotification(OperationNotice::BackgroundApplied);
  });
  worker.join();
  Check(tray.received.empty(), "pipe worker never displays a notification directly");
  tray.ApplyRefresh();
  Check(tray.refreshed.valid && !tray.refreshed.disabled &&
            tray.received == std::vector<OperationNotice>{OperationNotice::BackgroundApplied},
        "completion survives coalesced tray refreshes");
  Check(tray.notification_thread == GetCurrentThreadId(), "notification dispatch stays on the message thread");
  tray.ApplyRefresh();
  Check(tray.received.size() == 1, "extra posted messages do not repeat notifications");
  tray.RequestNotification(OperationNotice::None);
  tray.ApplyRefresh();
  Check(tray.received.size() == 1, "closing without applying does not emit a result");
  tray.RequestNotification(OperationNotice::ServiceRestarted);
  tray.DisableRefresh();
  tray.ApplyRefresh();
  Check(tray.received.size() == 1, "shutdown discards pending result notifications");
  DestroyWindow(window);
}

int main() {
  try {
    QueueTest();
    Check(weasel::AppearanceNotice(true, true, false, true) == OperationNotice::BackgroundApplied,
          "new or cropped image reports background applied");
    Check(weasel::AppearanceNotice(true, true, true, true) == OperationNotice::SkinApplied,
          "skin mode reports skin settings instead of image mode");
    Check(weasel::AppearanceNotice(false, true, false, true) == OperationNotice::BackgroundRemoved,
          "removal never reports a new image");
    Check(weasel::AppearanceNotice(true, true, false, false) == OperationNotice::AppearanceApplied,
          "color/font changes do not claim a new image");
    Check(weasel::DeploymentNotice(OperationNotice::BackgroundApplied, true, true) == OperationNotice::BackgroundApplied,
          "successful deployment keeps the actual operation");
    Check(weasel::DeploymentNotice(OperationNotice::BackgroundApplied, false, true) == OperationNotice::DeploymentFailed,
          "deployment failure never reports applied");
    Check(weasel::DeploymentNotice(OperationNotice::BackgroundApplied, true, false) == OperationNotice::ServiceUnavailable,
          "saved settings without a service do not report applied");
    Check(weasel::ReadyNotice(OperationNotice::BackgroundApplied, false) == OperationNotice::ServiceUnavailable,
          "connected but disabled service does not report applied");
    Check(weasel::ReadyNotice(OperationNotice::ServiceRestarted, true) == OperationNotice::ServiceRestarted,
          "restart reports restart, not maintenance");
    Check(weasel::ReadyNotice(OperationNotice::ServiceRestarted, false) == OperationNotice::ServiceStartFailed,
          "unsuccessful restart never reports ready");
    Check(weasel::ReadyNotice(OperationNotice::DeploymentFailed, false) == OperationNotice::DeploymentFailed,
          "service failure does not obscure deployment failure");
    Check(std::wstring_view(weasel::DescribeNotice(OperationNotice::None).traditional).empty(),
          "cancel or close has no result notification");
    Check(std::wstring_view(weasel::DescribeNotice(OperationNotice::BackgroundApplied).traditional)
              == L"已經套用新的背景圖片 ( •̀ ω •́ )✧",
          "background success uses the requested message and expression");
    for (unsigned id = static_cast<unsigned>(OperationNotice::AppearanceApplied);
         id <= static_cast<unsigned>(OperationNotice::SyncFailed); ++id) {
      const auto message = weasel::DescribeNotice(static_cast<OperationNotice>(id));
      for (const auto text : {message.traditional, message.simplified, message.english}) {
        const std::wstring_view value(text);
        if (value.empty() || value.size() >= 256 || value.find(L"維護中") != value.npos ||
            value.find(L"维护中") != value.npos || value.find(L"maintenance") != value.npos)
          throw std::runtime_error("incorrect or oversized result notification");
      }
    }
    std::cout << "PASS all operation messages are translated and fit the system notification\n";
    return 0;
  } catch (const std::exception& error) {
    std::cerr << "FAIL " << error.what() << '\n';
    return 1;
  }
}
