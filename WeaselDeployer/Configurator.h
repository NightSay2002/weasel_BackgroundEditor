#pragma once
#include <WeaselNotifications.h>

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
  int SyncUserData();
};
