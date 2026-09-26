# 小狼毫 Background Editor

**小狼毫輸入法外觀編輯器：自訂圖片背景、透明皮膚、字型與顏色，並儲存多組配置。**

[下載一鍵安裝包](https://github.com/NightSay2002/weasel_BackgroundEditor/releases/latest) · [回報問題](https://github.com/NightSay2002/weasel_BackgroundEditor/issues)

在 [小狼毫 / Rime](https://github.com/rime/weasel) 上加入視覺化外觀編輯器。不必手寫配色檔，也不需要 `skin.ini`。

## 新增功能

- **圖片背景**：上傳圖片、拖曳裁剪、調整透明度，邊改邊看預覽。
- **可伸縮皮膚**：透明 PNG 自訂字碼與候選區，設定延伸點；輸入變長時延長中段，不把兩端圖案拉變形。
- **橫排／直排設定**：兩種方向分開設定，圖片模式與皮膚模式各自保存圖片，不互相覆蓋。
- **顏色與字型設定**：文字、字碼、選中色、背景色分開調整，支援自訂字型。
- **配置管理**：建立、儲存、切換或刪除外觀配置。

候選註解已移除，畫面只留下字碼與候選文字。

操作通知會區分背景圖片、皮膚、外觀設定與服務重啟的結果；取消或關閉外觀設定不會顯示「維護中」。套用失敗時會顯示錯誤，而非成功通知。

## 開始使用

1. 到 **[Releases](https://github.com/NightSay2002/weasel_BackgroundEditor/releases/latest)** 的 **Assets** 下載 `Weasel-BackgroundEditor-*-Setup.exe`，不是 Source code。
2. 執行安裝包並允許 Windows 管理員確認。
3. 從小狼毫選單開啟 **外觀設定**，或從開始功能表選擇 **Weasel Background Editor → Appearance Settings**，選圖、調整、套用。

適用於 **Windows 10 / 11 x64**，包含 32 位元應用程式輸入元件。更新後請重新開啟正在使用輸入法的應用程式。

目前為 **早期版本**。封裝、程式啟動、隔離首次部署與繪圖測試已通過；完整全新 Windows 安裝／解除安裝驗證仍待完成。

安裝不覆寫既有的個人詞庫、圖片或外觀配置。不附個人圖片與第三方角色皮膚。安裝包尚未數位簽署，請只從本專案 Releases 下載並核對 SHA-256；不要停用防毒軟體。

## 開發

[建置與打包](docs/BUILD.md) · [免安裝預覽與測試](custom/DEV-MODE.md)

以正式引擎和繪圖程式輸出 PNG 與測試報告，不必每次安裝或操作桌面視窗。

---

基於 Rime / Weasel，遵循 [GPL-3.0](LICENSE.txt)。感謝原專案及所有上游貢獻者；本專案為獨立修改版，非 Rime 官方發行。其他資料授權見 [ATTRIBUTION](custom/ATTRIBUTION.md)。
