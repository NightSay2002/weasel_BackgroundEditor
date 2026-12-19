# 小狼毫 Background Editor

**Windows 速成輸入法，內建香港粵語聯想和圖像化外觀編輯器。** 用倉頡首尾兩碼輸入，選字後可接着選下一個字。想換背景、字型或候選字排版，直接在「外觀設定」預覽和套用。

[下載安裝包](https://github.com/NightSay2002/weasel_BackgroundEditor/releases/latest) · [建置新版](docs/BUILD.md) · [回報問題](https://github.com/NightSay2002/weasel_BackgroundEditor/issues)

> **版本提示**　以下介紹的是 `master` 的新版預設。已發佈的 **v0.1.0** 未內建這套速成與聯想設定。下載時請確認版本及發行說明。

## 先打一句「你好」

輸入 `of`（人、火），按 **Enter** 確認「你」，再按 **4** 選「好」。如果不需要下一個字，按一次 **Backspace** 就能收起聯想，保留「你好」。

![速成操作示意圖。輸入 of、按 Enter、選第 4 個聯想字，最後按 Backspace 收起選單。](docs/quick5-flow.svg)

示意圖只列出前五項。實際每頁顯示 **9 個**，可用 `=` 和 `-` 翻頁。聯想保留香港詞庫的優先次序，再從粵語詞表補上其餘不重複的單字。候選數量和次序會隨輸入內容及個人詞庫而變。

## 安裝及切換

1. 在 [Releases](https://github.com/NightSay2002/weasel_BackgroundEditor/releases) 的 **Assets** 下載 `Weasel-BackgroundEditor-*-Setup.exe` 和同版 `SHA256SUMS.txt`。支援 Windows 10／11 x64，包含 32 位元應用程式的輸入元件。
2. 在下載資料夾用 PowerShell 執行 `Get-FileHash .\Weasel-BackgroundEditor-*-Setup.exe`，核對所選版本的 SHA-256。安裝包尚未簽署，請保留 Windows 防護。
3. 雙擊安裝包，以同一帳戶確認管理員提示。完成後重新開啟要打字的程式，用 **Win + 空白鍵** 切換到小狼毫。
4. 新設定檔預設使用速成。已有個人設定的使用者可按 **F4** 選擇方案，或從小狼毫選單開啟「輸入法設定」勾選速成。

## 常用按鍵

| 按鍵 | 速成模式下的動作 |
| --- | --- |
| Enter／數字鍵盤 Enter | 確認反白的候選字。沒有候選字時交給應用程式處理 |
| 1–9 | 選取本頁對應的候選字 |
| Page Down／Page Up | 下一頁／上一頁 |
| Backspace | 聯想時先收起選單，再按才刪字。組字時照常退碼 |
| Esc | 取消組字或收起聯想 |
| 左／右 Shift | 切換中英文。未選字時直接送出已打的英文字母，例如 `of` |
| Caps Lock | 控制英文大小寫，不切換中英文 |
| Ctrl + V | 貼上。若正在組字，先確認目前輸入 |
| F4 | 切換方案或開關聯想 |

在 Windows 檔案總管，選完字只剩聯想選單時，按 **Enter** 會收起聯想並交給檔案總管完成重新命名。

## 換上自己的背景

<table>
<tr>
<td width="200" align="center"><img src="custom/defaults/quick5-night.png" width="180" alt="預設直排背景，黑紅色調的角色插圖"></td>
<td valign="top">

### 預設直排外觀

深色背景、白色文字、藍色反白，字號 20。預設字型為 Arial Rounded MT，未安裝時由系統替代。左圖為新版採用的裁切背景。

### 自訂步驟

1. 在小狼毫選單選「背景圖片」，或從開始功能表開啟 **Weasel Background Editor → Appearance Settings**。
2. 選擇橫排或直排，匯入圖片，調整裁切範圍和透明度。
3. 預覽候選字、字碼及反白顏色，按「套用」。兩種排列可分開儲存，也可建立多組外觀配置。

透明 PNG 皮膚支援設定伸縮區域，讓候選欄變長時仍能保留圖案兩端的比例。

</td>
</tr>
</table>

## 使用與開發

- **保留個人設定**　新版將預設值放在共用資料夾。個人設定放在 `%APPDATA%\Rime` 或自訂的使用者資料夾。更新前請備份，既有的 `*.custom.yaml` 可能覆蓋新版預設。
- **安裝失敗**　先關閉輸入法及外觀設定視窗，查看 `%LOCALAPPDATA%\WeaselBackgroundEditor\install.log` 和 `admin.log`。回報時請遮去帳戶名稱和私人路徑。
- **開發者**　[建置與打包](docs/BUILD.md) · [免安裝預覽](custom/DEV-MODE.md) · [速成設定](custom/quick5.custom.yaml) · [詞庫與素材來源](custom/ATTRIBUTION.md)

本專案基於 [Rime / Weasel](https://github.com/rime/weasel)，為獨立修改版。程式碼採用 [GPL-3.0](LICENSE.txt)。詞庫、第三方元件與插圖的授權見[來源說明](custom/ATTRIBUTION.md)。
