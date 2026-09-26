#pragma once

namespace weasel {

// Sent through the existing tray-command IPC; existing command IDs stay unchanged.
enum class OperationNotice : unsigned {
  None = 0,
  AppearanceApplied = 41000,
  BackgroundApplied,
  SkinApplied,
  BackgroundRemoved,
  SettingsApplied,
  DeploymentFinished,
  DeploymentFailed,
  SettingsSaveFailed,
  ServiceUnavailable,
  ServiceStarted,
  ServiceRestarted,
  ServiceStartFailed,
  DictionaryClosed,
  SyncFinished,
  SyncFailed,
};

inline OperationNotice DeploymentNotice(OperationNotice success,
                                        bool deployed,
                                        bool service_ready) {
  if (!deployed) return OperationNotice::DeploymentFailed;
  if (!service_ready) return OperationNotice::ServiceUnavailable;
  return success;
}

inline OperationNotice AppearanceNotice(bool has_image,
                                        bool had_image,
                                        bool skin,
                                        bool image_changed) {
  if (!has_image) return had_image ? OperationNotice::BackgroundRemoved
                                  : OperationNotice::AppearanceApplied;
  if (skin) return OperationNotice::SkinApplied;
  return image_changed ? OperationNotice::BackgroundApplied
                       : OperationNotice::AppearanceApplied;
}

inline OperationNotice ReadyNotice(OperationNotice notice, bool ready) {
  if (ready) return notice;
  switch (notice) {
    case OperationNotice::AppearanceApplied:
    case OperationNotice::BackgroundApplied:
    case OperationNotice::SkinApplied:
    case OperationNotice::BackgroundRemoved:
    case OperationNotice::SettingsApplied:
    case OperationNotice::DeploymentFinished:
      return OperationNotice::ServiceUnavailable;
    case OperationNotice::ServiceStarted:
    case OperationNotice::ServiceRestarted:
    case OperationNotice::DictionaryClosed:
    case OperationNotice::SyncFinished:
      return OperationNotice::ServiceStartFailed;
    default:
      return notice;
  }
}

struct OperationMessage {
  const wchar_t* traditional;
  const wchar_t* simplified;
  const wchar_t* english;
  bool error = false;
};

inline OperationMessage DescribeNotice(OperationNotice notice) {
  switch (notice) {
    case OperationNotice::BackgroundApplied:
      return {L"已經套用新的背景圖片 ( •̀ ω •́ )✧", L"已经应用新的背景图片 ( •̀ ω •́ )✧", L"New background image applied."};
    case OperationNotice::SkinApplied:
      return {L"已套用皮膚設定 ( •̀ ω •́ )✧", L"已应用皮肤设置 ( •̀ ω •́ )✧", L"Skin settings applied."};
    case OperationNotice::BackgroundRemoved:
      return {L"已移除背景圖片", L"已移除背景图片", L"Background image removed."};
    case OperationNotice::AppearanceApplied:
      return {L"已套用外觀設定 ( •̀ ω •́ )✧", L"已应用外观设置 ( •̀ ω •́ )✧", L"Appearance settings applied."};
    case OperationNotice::SettingsApplied:
      return {L"已套用輸入法設定 ( •̀ ω •́ )✧", L"已应用输入法设置 ( •̀ ω •́ )✧", L"Input method settings applied."};
    case OperationNotice::DeploymentFinished:
      return {L"重新部署完成，可以繼續輸入 ( •̀ ω •́ )✧", L"重新部署完成，可以继续输入 ( •̀ ω •́ )✧", L"Deployment completed. Ready to type."};
    case OperationNotice::DeploymentFailed:
      return {L"套用設定失敗，請查看日誌後重新部署", L"应用设置失败，请查看日志后重新部署", L"Could not apply settings. Check the logs and deploy again.", true};
    case OperationNotice::SettingsSaveFailed:
      return {L"設定儲存失敗，變更尚未套用", L"设置保存失败，更改尚未应用", L"Could not save settings. Changes were not applied.", true};
    case OperationNotice::ServiceUnavailable:
      return {L"設定已儲存，但輸入服務未恢復；請啟動服務後重新部署", L"设置已保存，但输入服务未恢复；请启动服务后重新部署", L"Settings saved, but the input service is unavailable. Start it and deploy again.", true};
    case OperationNotice::ServiceStarted:
      return {L"輸入服務已啟動，可以開始打字 ( •̀ ω •́ )✧", L"输入服务已启动，可以开始打字 ( •̀ ω •́ )✧", L"Input service started. Ready to type."};
    case OperationNotice::ServiceRestarted:
      return {L"輸入服務已重新啟動 ( •̀ ω •́ )✧", L"输入服务已重新启动 ( •̀ ω •́ )✧", L"Input service restarted."};
    case OperationNotice::ServiceStartFailed:
      return {L"輸入服務尚未就緒，請等待部署完成或查看日誌", L"输入服务尚未就绪，请等待部署完成或查看日志", L"Input service is not ready. Wait for deployment or check the logs.", true};
    case OperationNotice::DictionaryClosed:
      return {L"詞庫管理已關閉，輸入服務已恢復", L"词库管理已关闭，输入服务已恢复", L"Dictionary manager closed. Input service resumed."};
    case OperationNotice::SyncFinished:
      return {L"使用者資料同步完成 ( •̀ ω •́ )✧", L"用户数据同步完成 ( •̀ ω •́ )✧", L"User data synchronization completed."};
    case OperationNotice::SyncFailed:
      return {L"使用者資料同步失敗，請查看日誌", L"用户数据同步失败，请查看日志", L"User data synchronization failed. Check the logs.", true};
    default:
      return {L"", L"", L""};
  }
}

}  // namespace weasel
