#include "stdafx.h"
#include "WeaselDeployer.h"
#include "Configurator.h"
#include "SwitcherSettingsDialog.h"
#include "UIStyleSettings.h"
#include "UIStyleSettingsDialog.h"
#include "BackgroundSettingsDialog.h"

#include "DictManagementDialog.h"
#include <WeaselConstants.h>
#include <WeaselIPC.h>
#include <WeaselIPCData.h>
#include <WeaselUtility.h>
#pragma warning(disable : 4005)
#include <rime_api.h>
#include <rime_levers_api.h>
#pragma warning(default : 4005)
#include <filesystem>
#include <fstream>
#include <atomic>
#include "WeaselDeployer.h"

static bool IsIsolated() {
  return GetEnvironmentVariableW(L"WEASEL_TEST_USER_DIR", NULL, 0) > 0;
}

static void NotifyResult(weasel::OperationNotice notice) {
  if (notice == weasel::OperationNotice::None) return;
  if (IsIsolated()) {
    std::ofstream(WeaselUserDataPath() / L"operation-result.txt")
        << static_cast<unsigned>(notice) << '\n';
    return;
  }
  weasel::Client client;
  if (client.Connect()) {
    client.TrayCommand(static_cast<unsigned>(notice));
  } else {
    const auto message = weasel::DescribeNotice(weasel::ReadyNotice(notice, false));
    const auto language = GetThreadUILanguage();
    const auto text = PRIMARYLANGID(language) != LANG_CHINESE ? message.english
        : language == MAKELANGID(LANG_CHINESE, SUBLANG_CHINESE_SIMPLIFIED)
            ? message.simplified : message.traditional;
    MessageBoxW(NULL, text, get_weasel_ime_name().c_str(), MB_OK | MB_ICONWARNING);
  }
}

int Configurator::BackgroundSettings() {
  auto* module = rime_get_api()->find_module("levers");
  if (!module) return 1;
  auto* api = reinterpret_cast<RimeLeversApi*>(module->get_api());
  UIStyleSettings settings;
  if (!api->load_settings(settings.settings())) return 1;
  BackgroundSettingsDialog dialog(&settings);
  if (dialog.DoModal() != IDOK) return 0;
  if (!api->save_settings(settings.settings())) {
    NotifyResult(weasel::OperationNotice::SettingsSaveFailed);
    return 1;
  }
  return UpdateWorkspace(true, dialog.AppliedNotice());
}

static void CreateFileIfNotExist(std::string filename) {
  std::filesystem::path file_path = WeaselUserDataPath() / u8tow(filename);
  DWORD dwAttrib = GetFileAttributes(file_path.c_str());
  if (!(INVALID_FILE_ATTRIBUTES != dwAttrib &&
        0 == (dwAttrib & FILE_ATTRIBUTE_DIRECTORY))) {
    std::wofstream o(file_path.c_str(), std::ios::app);
    o.close();
  }
}
Configurator::Configurator() {
  CreateFileIfNotExist("default.custom.yaml");
  CreateFileIfNotExist("weasel.custom.yaml");
}

void Configurator::Initialize() {
  RIME_STRUCT(RimeTraits, weasel_traits);
  std::string shared_dir = wtou8(WeaselSharedDataPath().wstring());
  std::string user_dir = wtou8(WeaselUserDataPath().wstring());
  weasel_traits.shared_data_dir = shared_dir.c_str();
  weasel_traits.user_data_dir = user_dir.c_str();
  weasel_traits.prebuilt_data_dir = weasel_traits.shared_data_dir;
  std::string distribution_name = wtou8(get_weasel_ime_name());
  weasel_traits.distribution_name = distribution_name.c_str();
  weasel_traits.distribution_code_name = WEASEL_CODE_NAME;
  weasel_traits.distribution_version = WEASEL_VERSION;
  weasel_traits.app_name = "rime.weasel";
  std::string log_dir = WeaselLogPath().u8string();
  weasel_traits.log_dir = log_dir.c_str();
  RimeApi* rime_api = rime_get_api();
  assert(rime_api);
  rime_api->setup(&weasel_traits);
  LOG(INFO) << "WeaselDeployer reporting.";
  rime_api->deployer_initialize(NULL);
}

static bool configure_switcher(RimeLeversApi* api,
                               RimeSwitcherSettings* switchcer_settings,
                               bool* reconfigured) {
  RimeCustomSettings* settings = (RimeCustomSettings*)switchcer_settings;
  if (!api->load_settings(settings))
    return false;
  SwitcherSettingsDialog dialog(switchcer_settings);
  if (dialog.DoModal() == IDOK) {
    if (api->save_settings(settings))
      *reconfigured = true;
    return true;
  }
  return false;
}

static bool configure_ui(RimeLeversApi* api,
                         UIStyleSettings* ui_style_settings,
                         bool* reconfigured) {
  RimeCustomSettings* settings = ui_style_settings->settings();
  if (!api->load_settings(settings))
    return false;
  UIStyleSettingsDialog dialog(ui_style_settings);
  if (dialog.DoModal() == IDOK) {
    if (api->save_settings(settings))
      *reconfigured = true;
    return true;
  }
  return false;
}

int Configurator::Run(bool installing) {
  RimeModule* levers = rime_get_api()->find_module("levers");
  if (!levers)
    return 1;
  RimeLeversApi* api = (RimeLeversApi*)levers->get_api();
  if (!api)
    return 1;

  bool reconfigured = false;

  RimeSwitcherSettings* switcher_settings = api->switcher_settings_init();
  UIStyleSettings ui_style_settings;

  bool skip_switcher_settings =
      installing && !api->is_first_run((RimeCustomSettings*)switcher_settings);
  bool skip_ui_style_settings =
      installing && !api->is_first_run(ui_style_settings.settings());

  (skip_switcher_settings ||
   configure_switcher(api, switcher_settings, &reconfigured)) &&
      (skip_ui_style_settings ||
       configure_ui(api, &ui_style_settings, &reconfigured));

  api->custom_settings_destroy((RimeCustomSettings*)switcher_settings);

  if (installing || reconfigured) {
    return UpdateWorkspace(reconfigured, reconfigured
        ? weasel::OperationNotice::SettingsApplied
        : weasel::OperationNotice::DeploymentFinished);
  }
  return 0;
}

int Configurator::UpdateWorkspace(bool report_errors, weasel::OperationNotice success) {
  HANDLE hMutex = CreateMutex(NULL, TRUE, L"WeaselDeployerMutex");
  if (!hMutex) {
    LOG(ERROR) << "Error creating WeaselDeployerMutex.";
    return 1;
  }
  if (GetLastError() == ERROR_ALREADY_EXISTS) {
    LOG(WARNING) << "another deployer process is running; aborting operation.";
    CloseHandle(hMutex);
    if (report_errors) {
      // MessageBox(NULL,
      // L"正在執行另一項部署任務，方纔所做的修改將在輸入法再次啓動後生效。",
      // L"【小狼毫】", MB_OK | MB_ICONINFORMATION);
      MSG_BY_IDS(IDS_STR_DEPLOYING_RESTARTREQ, IDS_STR_WEASEL,
                 MB_OK | MB_ICONINFORMATION);
    }
    return 1;
  }

  weasel::Client client;
  const bool isolated = IsIsolated();
  if (!isolated && client.Connect()) {
    LOG(INFO) << "Turning WeaselServer into maintenance mode.";
    client.StartMaintenance();
  }

  bool deployed = false;
  {
    RimeApi* rime = rime_get_api();
    // initialize default config, preset schemas
    const bool workspace_ok = rime->deploy();
    // initialize weasel config
    const bool appearance_ok = rime->deploy_config_file("weasel.yaml", "config_version");
    deployed = workspace_ok && appearance_ok;
  }

  CloseHandle(hMutex);  // should be closed before resuming service.

  const bool connected = !isolated && client.Connect();
  if (connected) {
    LOG(INFO) << "Resuming service.";
    client.EndMaintenance();
  }
  NotifyResult(weasel::DeploymentNotice(success, deployed, isolated || connected));
  return deployed ? 0 : 1;
}

int Configurator::DictManagement() {
  HANDLE hMutex = CreateMutex(NULL, TRUE, L"WeaselDeployerMutex");
  if (!hMutex) {
    LOG(ERROR) << "Error creating WeaselDeployerMutex.";
    return 1;
  }
  if (GetLastError() == ERROR_ALREADY_EXISTS) {
    LOG(WARNING) << "another deployer process is running; aborting operation.";
    CloseHandle(hMutex);
    // MessageBox(NULL, L"正在執行另一項部署任務，請稍候再試。", L"【小狼毫】",
    // MB_OK | MB_ICONINFORMATION);
    MSG_BY_IDS(IDS_STR_DEPLOYING_WAIT, IDS_STR_WEASEL,
               MB_OK | MB_ICONINFORMATION);
    return 1;
  }

  weasel::Client client;
  if (client.Connect()) {
    LOG(INFO) << "Turning WeaselServer into maintenance mode.";
    client.StartMaintenance();
  }

  {
    RimeApi* rime = rime_get_api();
    if (RIME_API_AVAILABLE(rime, run_task)) {
      rime->run_task("installation_update");  // setup user data sync dir
    }
    DictManagementDialog dlg;
    dlg.DoModal();
  }

  CloseHandle(hMutex);  // should be closed before resuming service.

  if (client.Connect()) {
    LOG(INFO) << "Resuming service.";
    client.EndMaintenance();
  }
  NotifyResult(weasel::OperationNotice::DictionaryClosed);
  return 0;
}

int Configurator::SyncUserData() {
  HANDLE hMutex = CreateMutex(NULL, TRUE, L"WeaselDeployerMutex");
  if (!hMutex) {
    LOG(ERROR) << "Error creating WeaselDeployerMutex.";
    return 1;
  }
  if (GetLastError() == ERROR_ALREADY_EXISTS) {
    LOG(WARNING) << "another deployer process is running; aborting operation.";
    CloseHandle(hMutex);
    // MessageBox(NULL, L"正在執行另一項部署任務，請稍候再試。", L"【小狼毫】",
    // MB_OK | MB_ICONINFORMATION);
    MSG_BY_IDS(IDS_STR_DEPLOYING_WAIT, IDS_STR_WEASEL,
               MB_OK | MB_ICONINFORMATION);
    return 1;
  }

  weasel::Client client;
  if (client.Connect()) {
    LOG(INFO) << "Turning WeaselServer into maintenance mode.";
    client.StartMaintenance();
  }

  bool synced = false;
  {
    RimeApi* rime = rime_get_api();
    std::atomic<bool> failed{false};
    rime->set_notification_handler(
        [](void* state, uintptr_t, const char* type, const char* value) {
          if (type && value && !strcmp(type, "deploy") && !strcmp(value, "failure"))
            static_cast<std::atomic<bool>*>(state)->store(true);
        }, &failed);
    synced = rime->sync_user_data();
    if (!synced) {
      LOG(ERROR) << "Error synching user data.";
    } else {
      rime->join_maintenance_thread();
      synced = !failed.load();
    }
    rime->set_notification_handler(nullptr, nullptr);
  }

  CloseHandle(hMutex);  // should be closed before resuming service.

  if (client.Connect()) {
    LOG(INFO) << "Resuming service.";
    client.EndMaintenance();
  }
  NotifyResult(synced ? weasel::OperationNotice::SyncFinished
                      : weasel::OperationNotice::SyncFailed);
  return synced ? 0 : 1;
}
