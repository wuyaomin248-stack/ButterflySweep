# 来源与许可

ButterflySweep 通过 Cabbird 的公开 C ABI 实现，采用 [AGPL-3.0-only](LICENSE)。当前源码版本为 `0.8.1+local.report-mail.1`，当前安装包为 `0.8.1-report-mail.1`；“官服版”仅指国服官方客户端适配目标，不代表官方授权。

`Cabbird-1.2.0/include/cabbird/sdk/` 包含 28 份 Cabbird v1.2.0 公开 SDK 头文件，保留其原始内容。来源：

- 项目：https://github.com/CabbirdAP/Cabbird
- 固定版本：https://github.com/CabbirdAP/Cabbird/tree/v1.2.0
- 本地 SDK 发布包声明的许可证：AGPL-3.0-only

本仓库分发 ButterflySweep 的对应源码和构建所用公开头文件。Release 安装包提供插件 DLL、中文本地化、可选示例路线、安装说明、校验值、许可证及对应源码。

`ButterflySweep/damage.lua` 依据 Kibo 的伤害元素执行流程改写，来源 https://github.com/CabbirdAP/Kibo/blob/095388b718a8bdafca5f0182dd1bbdde5a2e4f95/src/lua/aura.lua ，固定提交日期2026-12-03，许可证AGPL-3.0。仅保留逐目标伤害构造与执行，使用本插件原有的白名单、特殊保护和路线调度。

游戏名称、商标、画面、图标及游戏数据等权利归各自权利人所有。Windows、Unity、IL2CPP、Azur Promilia 与 Cabbird 名称归各自权利人所有；对这些名称的引用仅用于说明兼容性与来源，不表示合作、授权或背书。本仓库不分发游戏客户端或第三方地图素材包。

第三方代码的来源及许可按上述说明保留；第三方素材不因被引用而自动适用本项目代码许可证。权利反馈与使用风险见[素材来源与免责声明](README.md#素材来源与免责声明)。
