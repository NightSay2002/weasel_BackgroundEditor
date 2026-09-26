#include "stdafx.h"
#include "WeaselTrayIcon.h"
#include <atlstr.h>

// nasty
#include <resource.h>

static UINT mode_icon[] = {IDI_ZH, IDI_ZH, IDI_EN, IDI_RELOAD};

WeaselTrayIcon::WeaselTrayIcon(weasel::UI& ui)
    : m_style(ui.style()),
      m_status(ui.status()),
      m_mode(INITIAL),
      m_schema_zhung_icon(),
      m_schema_ascii_icon() {}

void WeaselTrayIcon::CustomizeMenu(HMENU hMenu) {}

LRESULT WeaselTrayIcon::OnTrayNotification(WPARAM id, LPARAM event) {
  if ((event == NIN_BALLOONHIDE || event == NIN_BALLOONTIMEOUT ||
       event == NIN_BALLOONUSERCLICK) && m_mode == INITIAL)
    RemoveIcon();
  return CSystemTray::OnTrayNotification(id, event);
}

BOOL WeaselTrayIcon::Create(HWND hTargetWnd) {
  HMODULE hModule = GetModuleHandle(NULL);
  CIcon icon;
  icon.LoadIconW(IDI_ZH);
  BOOL bRet =
      CSystemTray::Create(hModule, NULL, WM_WEASEL_TRAY_NOTIFY,
                          get_weasel_ime_name().c_str(), icon, IDR_MENU_POPUP);
  if (hTargetWnd) {
    SetTargetWnd(hTargetWnd);
  }
  if (!m_style.display_tray_icon) {
    RemoveIcon();
  } else {
    AddIcon();
  }
  return bRet;
}

void WeaselTrayIcon::RequestRefresh() {
  std::lock_guard<std::mutex> lock(m_state_mutex);
  if (!m_refresh_enabled) {
    return;
  }
  m_pending_state = WeaselTrayIconState::From(m_style, m_status);
  if (m_refresh_pending) {
    return;
  }
  m_refresh_pending = true;
  if (!::PostMessage(GetTargetWnd(), WM_WEASEL_SERVICE_NOTIFY, 0, 0)) {
    m_refresh_pending = false;
  }
}

void WeaselTrayIcon::RequestNotification(weasel::OperationNotice notice) {
  if (notice == weasel::OperationNotice::None) return;
  std::lock_guard<std::mutex> lock(m_state_mutex);
  if (!m_refresh_enabled) return;
  m_pending_notifications.push_back(notice);
  if (!::PostMessage(GetTargetWnd(), WM_WEASEL_SERVICE_NOTIFY, 0, 0))
    m_pending_notifications.pop_back();
}

void WeaselTrayIcon::ApplyRefresh() {
  WeaselTrayIconState state;
  std::vector<weasel::OperationNotice> notifications;
  {
    std::lock_guard<std::mutex> lock(m_state_mutex);
    if (!m_refresh_enabled || (!m_refresh_pending && m_pending_notifications.empty())) {
      return;
    }
    if (m_refresh_pending) state = m_pending_state;
    notifications.swap(m_pending_notifications);
    m_refresh_pending = false;
    m_refresh_in_progress = true;
  }
  if (state.valid) Refresh(state);
  for (auto notice : notifications) ShowOperationNotification(notice);
  {
    std::lock_guard<std::mutex> lock(m_state_mutex);
    m_refresh_in_progress = false;
  }
  m_state_cv.notify_all();
}

void WeaselTrayIcon::DisableRefresh() {
  std::unique_lock<std::mutex> lock(m_state_mutex);
  m_refresh_enabled = false;
  m_refresh_pending = false;
  m_pending_notifications.clear();
  m_state_cv.wait(lock, [this] { return !m_refresh_in_progress; });
}

void WeaselTrayIcon::Refresh(const WeaselTrayIconState& state) {
  if (!state.display_tray_icon && !state.disabled) {
    if (m_mode != INITIAL || Visible()) {
      RemoveIcon();
      m_mode = INITIAL;
    }
    return;
  }
  WeaselTrayMode mode = state.disabled     ? DISABLED
                        : state.ascii_mode ? ASCII
                                           : ZHUNG;
  /* change icon, when
          1,mode changed
          2,icon changed
          3,both m_schema_zhung_icon and state.current_zhung_icon empty(for
     initialize) 4,both m_schema_ascii_icon and state.current_ascii_icon
     empty(for initialize)
  */
  if (mode != m_mode || m_schema_zhung_icon != state.current_zhung_icon ||
      (m_schema_zhung_icon.empty() && state.current_zhung_icon.empty()) ||
      m_schema_ascii_icon != state.current_ascii_icon ||
      (m_schema_ascii_icon.empty() && state.current_ascii_icon.empty())) {
    ShowIcon();
    m_mode = mode;
    m_schema_zhung_icon = state.current_zhung_icon;
    m_schema_ascii_icon = state.current_ascii_icon;
    if (mode == ASCII) {
      if (m_schema_ascii_icon.empty())
        SetIcon(mode_icon[mode]);
      else
        SetIcon(m_schema_ascii_icon.c_str());
    } else if (mode == ZHUNG) {
      if (m_schema_zhung_icon.empty())
        SetIcon(mode_icon[mode]);
      else
        SetIcon(m_schema_zhung_icon.c_str());
    } else
      SetIcon(mode_icon[mode]);
  } else if (!Visible()) {
    ShowIcon();
  }
}

void WeaselTrayIcon::ShowOperationNotification(weasel::OperationNotice notice) {
  // Keep all Shell_NotifyIcon calls on the server message thread.
  const auto message = weasel::DescribeNotice(notice);
  const auto language = GetThreadUILanguage();
  const wchar_t* text = message.english;
  if (PRIMARYLANGID(language) == LANG_CHINESE)
    text = language == MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED)
               ? message.simplified : message.traditional;
  if (!text[0]) return;
  ShowIcon();
  ShowBalloon(text, get_weasel_ime_name().c_str(),
              message.error ? NIIF_ERROR : NIIF_INFO);
}
