# 小狼毫 Background Editor

**Windows 速成輸入法，內建香港粵語聯想和圖像化外觀編輯器。** 用倉頡首尾兩碼輸入，選字後可接着選下一個字。想換背景、字型或候選字排版，直接在「外觀設定」預覽和套用。

[下載安裝包](https://github.com/NightSay2002/weasel_BackgroundEditor/releases/latest) · [建置新版](docs/BUILD.md) · [回報問題](https://github.com/NightSay2002/weasel_BackgroundEditor/issues)

> **版本提示**　以下介紹的是 `master` 的新版預設。已發佈的 **v0.1.0** 未內建這套速成與聯想設定。下載時請確認版本及發行說明。

## 速成與粵語聯想

<table>
<tr>
<td align="center" width="180"><img src="docs/screenshots/candidates.png" width="150" alt="小狼毫直排候選窗，顯示九個選項，第一項「中」以藍色反白"></td>
<td valign="middle">

### 直排候選窗

深色圖片襯托白色文字，藍色反白標示目前選項。每頁最多顯示 **9 個候選字**，按 **1–9** 選字，按 `=` 或 `-` 翻頁。

### 試打「你好」

1. 輸入 `of`（人、火），按 **Enter** 確認「你」。
2. 從聯想選單選「好」。在全新設定檔中，按 **4** 即可選取。
3. 按一次 **Backspace** 收起聯想，保留「你好」。

聯想會先列出香港詞庫的常用字，再從粵語詞表補上其餘不重複的單字。候選次序會隨輸入內容及個人詞庫而變。

</td>
</tr>
</table>

## 自訂外觀

在小狼毫選單選「背景圖片」，或從開始功能表開啟 **Weasel Background Editor → Appearance Settings**。右側會即時預覽調整結果。

### 背景圖片與皮膚

在「背景」選擇直向或橫向排列，按「選圖並構圖」匯入圖片，再調整縮放和不透明度。兩種排列可分開儲存。使用透明 PNG 皮膚時，還可以指定伸縮區域，保留兩端圖案的比例。

![外觀設定的背景分頁，左側可選取圖片、構圖和設定不透明度，右側即時預覽直排候選字](docs/screenshots/background.png)

### 色彩與字體

在「色彩」按色塊，分別調整文字、序號、選中底色及邊框。在「字體」可更換字型和字號。預設使用 Arial Rounded MT、字號 20，未安裝該字型時由系統替代。

![外觀設定的色彩分頁，展示白色文字、藍色選中底色、紅色邊框與右側候選窗預覽](docs/screenshots/colors.png)

想保留多套外觀，可在「外觀配置」輸入名稱並按「建立新配置」。完成後按 **套用並關閉**。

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

## 使用與開發

- **保留個人設定**　新版將預設值放在共用資料夾。個人設定放在 `%APPDATA%\Rime` 或自訂的使用者資料夾。更新前請備份，既有的 `*.custom.yaml` 可能覆蓋新版預設。
- **安裝失敗**　先關閉輸入法及外觀設定視窗，查看 `%LOCALAPPDATA%\WeaselBackgroundEditor\install.log` 和 `admin.log`。回報時請遮去帳戶名稱和私人路徑。
- **開發者**　[建置與打包](docs/BUILD.md) · [免安裝預覽](custom/DEV-MODE.md) · [速成設定](custom/quick5.custom.yaml) · [詞庫與素材來源](custom/ATTRIBUTION.md)

本專案基於 [Rime / Weasel](https://github.com/rime/weasel)，為獨立修改版。程式碼採用 [GPL-3.0](LICENSE.txt)。詞庫、第三方元件與插圖的授權見[來源說明](custom/ATTRIBUTION.md)。
