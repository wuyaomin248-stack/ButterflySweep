# 蓝色星原捉蝶 Mod · 官服版

《蓝色星原》（Azur Promilia）的普通蝶清场与巡回插件。**0.6.0 · 国服官方客户端 · Windows x64 · Cabbird 1.2.1**。

“官服版”指适配目标，插件为第三方非官方项目；其他客户端未验证，需自行适配。

> **使用前必须下坐骑，收回所有已召出的随从奇波；两种状态都解除后再开始。**

**[下载安装包](https://github.com/wuyaomin248-stack/ButterflySweep/releases/download/v0.6.0/ButterflySweep-0.6.0-cn-official-with-route.zip)** · [使用教程](docs/QUICKSTART.zh-CN.md) · [路线下载](routes/README.md) · [发布记录](https://github.com/wuyaomin248-stack/ButterflySweep/releases)

## 安装与使用

1. **退出游戏**，解压安装包，将 `plugins/ButterflySweep` 放到实际使用的 `Cabbird/plugins/` 下。
2. 已有自己的路线，**跳过 `config`**；需要附带路线，先备份原配置，再复制 `config`。
3. Cabbird 选择**国服**并核对官方客户端路径。进入大世界，按 **Insert → 插件 → 已安装 → 普通蝶清场**，启用并打开面板。
4. **下坐骑、收回所有随从奇波**，再点“扫描”→“开始持续清理”。
5. **巡回清理**：先“开始持续清理”，再到“巡回”页点“开始循环（两轮后等目标）”。需有当前地图的路线。
6. **停止或手动移动前**：点“停止”或按 **F8**。快捷键改过时，以面板显示为准。

普通使用下载上面的安装包即可；Source code 是源码。安装后应直接看到 `Cabbird/plugins/ButterflySweep/plugin.dll`。

## 功能与路线

- 清理小浮蝶、浮蝶、幻蝶、小夜蝠、夜蝠、影蝠六种普通目标，显示位置与今日确认击杀数。
- 发现特殊个体时停止清理，状态未知时不提交；玩家或地图变化会停止巡回。
- 同地图最多 **32 点**，支持单轮、循环和 JSON / CSV 导出。
- 循环跑完两轮后原地等新普通目标；**等待时不清理、不传送**，符合条件的新目标出现才继续。
- 附带路线：**地图 100，15 点，每点停留 5 秒、加载 5 秒**。新录路线默认停留 60 秒、加载 3 秒。

“捉蝶”指清场与巡回，特殊蝶需手动捕获。**隐藏界面用 Delete；关闭插件窗口会停止自动动作。** [更多说明](ButterflySweep/README.md)

## 0.6.0 更新

同步本地伤害路径修订，每个目标单次最多 8 段；修复已收回奇波的缓存被误判为仍在场。保留特殊目标保护、原路线与同步死亡计数，统一标注官服版及使用前提。[查看差异](https://github.com/wuyaomin248-stack/ButterflySweep/compare/v0.5.9...v0.6.0)

## 验证范围

18 组离线门禁通过，含 27 个生产 Lua 场景与 8 个真实 DLL 桥接场景。**当前官服版本的实机加载、野外清场、特殊目标和完整路线仍待分别验证**；历史 WeGame 加载记录不代表官服实测。模型消失、计数或 UID 变化不代表服务端刷新或闪光重抽。

## 源码与校验

[构建说明](ButterflySweep/README.md#构建与验证) · [SHA256SUMS.txt](https://github.com/wuyaomin248-stack/ButterflySweep/releases/download/v0.6.0/SHA256SUMS.txt)

安装包附对应源码、许可证和校验文件。采用 [AGPL-3.0-only](LICENSE)，公开 SDK 来自 [Cabbird v1.2.0](https://github.com/CabbirdAP/Cabbird/tree/v1.2.0)，见 [NOTICE](NOTICE.md)。

## 免责声明

<details>
<summary>第三方非官方 Mod，使用前阅读</summary>

- 本项目为第三方非官方开源 Mod，与《蓝色星原》的开发商、发行商及运营方无隶属、合作或背书关系；游戏名称、商标及相关素材的权利归各自权利人所有。
- 软件按“现状”提供，不承诺功能、兼容性、稳定性、使用收益或账号安全。游戏更新可能导致插件失效；使用可能引起崩溃、数据损失或账号处罚。
- 使用者应自行了解并遵守适用法律法规、游戏用户协议及运营规则，自行判断并承担使用风险。在适用法律允许的范围内，作者及贡献者不对使用或无法使用本项目造成的损失承担责任。
- 本声明不限制 AGPL-3.0-only 赋予的权利，也不排除适用法律规定不得排除的责任。

</details>
