#pragma once
#include <WeaselNotifications.h>

#include <string>
#include <vector>

class UIStyleSettings;

class Configurator {
 public:
  explicit Configurator();

  void Initialize();
  int Run(bool installing);
  int BackgroundSettings();
  int UpdateWorkspace(bool report_errors = false,
                      weasel::OperationNotice success = weasel::OperationNotice::DeploymentFinished);
  int DictManagement();
  int DictManagement(const std::vector<std::wstring>& args);
  int SyncUserData();
};
