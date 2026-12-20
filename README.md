# WhaleMind｜Windows 离线中试比价

原生 Win32 C++17 桌面界面，复用 C17 报价引擎。选择中试报价 CSV，按合格净交付量比价。

## 使用
1. 从 WhaleMind 中试短名单导出 CSV。报价列按真实回复填写，Excel 保存时选择 CSV UTF-8。
2. 双击 `WhaleMind.exe`；也可以先用随包的虚构案例 `50kg.csv`。
3. 选择 CSV，输入要求的合格净交付量，点击「比价」。不达标者不参与排名。满足目标且信息完整的报价只有在范围、币种、税费一致时才排名。所有比较都以合格净交付公斤数为分母，而不是投料或未检验交付量。

## 构建验证
GitHub Actions 的 **Build Windows desktop** 工作流用 Windows x64/MSVC 构建，运行真实 Windows 可执行文件的无界面测试，然后上传归档 `WhaleMind-Windows-x64`。本地可从仓库根目录双击或运行 `build-windows.cmd`，需要 Visual Studio Build Tools（C++ 桌面开发）。

应用没有签名；企业电脑请遵守软件安装政策。工作流的 smoke test 覆盖本地文件与计算，不替代对原生窗口的手工点验。

## 在线功能
「在线工作台」菜单提供材料库、项目报告、中试询价和套餐，使用网站同一版本及同一数据，需要网络。Actions 版本嵌入 Microsoft WebView2；未安装运行时可在系统浏览器打开，不影响离线比价。账户和跨站登录在系统浏览器完成；网站报告需要登录时请用该浏览器，内嵌视图的会话不会自动继承浏览器。
