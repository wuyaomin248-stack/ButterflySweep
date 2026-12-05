# 蓝色星原捉蝶 Mod · ButterflySweep

**适用游戏：《蓝色星原》（Azur Promilia），当前版本 0.5.5。** 这是装进 **Cabbird 1.2.0** 使用的插件，可以清理普通蝶、显示目标并按路线巡回。适用于 Windows x64；需要已兼容当前游戏版本的 Cabbird。

> **客户端测试范围：目前仅在 WeGame 客户端进行过测试；其他客户端尚未测试，需要使用者自行适配，不保证直接兼容。具体功能的验收情况见下方“验证范围”。**

**第一次使用：点这里看[零基础使用教程](docs/QUICKSTART.zh-CN.md)，从下载、放文件到点按钮，一步一步照做。**

[直接下载安装包](https://github.com/wuyaomin248-stack/ButterflySweep/releases/download/v0.5.5/ButterflySweep-0.5.5-with-route.zip) · [版本发布页](https://github.com/wuyaomin248-stack/ButterflySweep/releases/latest) · [详细功能说明](ButterflySweep/README.md) · [许可证](LICENSE)

## 已经有 Cabbird？先照这 4 步做

1. **下载并解压**上面的安装包。普通使用不需要下载 Source code，也不需要编译。
2. **退出游戏**，把解压包内 `plugins` 里的 `ButterflySweep` 文件夹，复制到自己的 `Cabbird/plugins/` 里。装好后应能直接找到 `Cabbird/plugins/ButterflySweep/plugin.dll`。已有自己的路线就不要复制 `config`。
3. **用 Cabbird 启动游戏**，进入大世界后按默认 **Insert**，在“插件 → 已安装”里启用并打开“普通蝶清场”。
4. **有同地图路线时**，先点“开始持续清理”，再点“开始循环（两轮后等目标）”。要结束或手动移动，点“停止”或按默认 **F8**；改过键就按面板显示的快捷键。

**两轮跑完后原地不动是正常等待。** 附近出现符合条件的新普通目标才继续；没有路线、找不到文件夹或不清楚怎么录点，按[零基础教程](docs/QUICKSTART.zh-CN.md)操作。

## 免责声明

- 本项目为第三方非官方开源 Mod，与《蓝色星原》的开发商、发行商及运营方无隶属、合作或背书关系；游戏名称、商标及相关素材的权利归各自权利人所有。
- 软件按“现状”提供，不承诺功能、兼容性、稳定性、使用收益或账号安全。游戏更新可能导致插件失效；使用可能引起崩溃、数据损失或账号处罚。
- 使用者应自行了解并遵守适用法律法规、游戏用户协议及运营规则，自行判断并承担使用风险。在适用法律允许的范围内，作者及贡献者不对使用或无法使用本项目造成的损失承担责任。
- 本声明不限制 AGPL-3.0-only 赋予的权利，也不排除适用法律规定不得排除的责任。

## 0.5.5 更新：两轮后原地等目标

循环完成两整轮、末点加载与停留结束后，角色留在末点等待；等待期间只扫描，不清理、不传送。新鲜完整扫描发现当前半径内出现等待开始时未在场且尚未提交清理的存活普通白名单目标后，从首点继续下一批两轮。旧个体、UID 暂时缺失、尸体、半径外和已提交目标不触发恢复，也不按固定时间自动重启。

等待保留原持续清理意图与移动暂停；需要手动移动时先停止。停止、快捷键、关闭面板、换玩家/地图或发现特殊目标会结束自动恢复；等待状态不保存，重载后保持停止。

## 功能

- 识别小浮蝶、浮蝶、幻蝶、小夜蝠、夜蝠、影蝠六种目标，显示距离、普通/特殊状态及位置标记。
- 清理一轮或持续清理普通目标；默认 **F8** 开始/停止，支持自定义快捷键。
- 发现闪光、异色、星彩或其他特殊参数时整批停止清理，特殊状态未知时也不提交。
- 保存同一地图内最多 **32 个点位**，支持录入当前位置、删除、排序、单轮巡回与循环巡回。
- 每点到达确认后独立加载、完整停留；玩家或实体快照短暂空窗时暂停，恢复后继续。
- 将路线导出为 **JSON 与 CSV**，保留地图、点位顺序、XYZ 精度和停留/加载时间。

这里的“清场”使用普通目标死亡接口；不等于自动捕获。UID 变化不证明刷新或重抽闪光，实际刷新周期与收益尚未确认。

## 下载与安装

打开 [Releases](https://github.com/wuyaomin248-stack/ButterflySweep/releases)，下载 `ButterflySweep-0.5.5-with-route.zip`。GitHub 自动生成的 “Source code” 文件是源码，不是安装包。

1. 在 Cabbird 中停用旧版 ButterflySweep，或正常退出游戏。
2. 解压安装包，将 `plugins/ButterflySweep/` 合并到自己的 Cabbird 资源目录中的 `plugins/ButterflySweep/`。
3. 需要示例路线时，再合并包内 `config/`。它包含地图 **100** 的 **15 个点**，每点停留 **5 秒**、加载 **5 秒**；替换同名配置前备份自己的路线。不需要示例路线就只复制 `plugins/`。
4. 启用插件。加载设置不会自动开始清理或巡回。
5. 要组合使用清场与巡回，先开启“持续清理”，再开启“开始循环”；F8 或“停止”结束自动动作。巡回期间如需手动移动，先停止巡回。

新录入路线的默认时间为每点停留 **60 秒**、加载 **3 秒**；示例路线使用上面的 5 秒/5 秒配置。

安装包同时附带完整对应源码 `source-0.5.5.zip`、AGPL 许可证、安装说明和文件校验值。发布页另提供独立源码包及 `SHA256SUMS.txt`。

在 PowerShell 中校验下载的安装包：

```powershell
Get-FileHash .\ButterflySweep-0.5.5-with-route.zip -Algorithm SHA256
```

0.5.5 安装包 SHA256：

```text
53016c7e1ba865c5037cf283012cf6f7eb27633f4e24974f49723b98115c78fb
```

## 分享路线

在路线时间设置下面点击“导出坐标”，再点“打开导出目录”。每次生成同名 JSON 和 CSV，目录为宿主提供的插件状态目录下的 `exports/`。

分享 JSON 即可。接收方停用插件后，备份原路线，将 JSON 改名为 `config-route-settings.json`，放入自己的 `config/plugins/local.butterfly-sweep/`，再启用插件。CSV 用于查看和整理，不作为导入文件。

## 从源码构建

仓库保存发布包的对应源码，以及 Cabbird `v1.2.0` 的 28 份公开 SDK 头文件。构建不需要游戏文件。

准备 Windows x64、Python 3.11+、MinGW-w64 GCC，并确保 `python` 和 `gcc` 在 `PATH` 中：

```powershell
git clone https://github.com/wuyaomin248-stack/ButterflySweep.git
Set-Location ButterflySweep
python -m pip install pefile
python ButterflySweep/build.py
```

产物在 `ButterflySweep/out/ButterflySweep/`。构建会执行严格编译、策略与巡回状态测试、真实 DLL 公开 ABI 测试、热键/停止交错/设置争锁/快照恢复/坐标导出回归，以及 PE、109 条本地化消息和服务能力检查；默认不安装、不连接游戏。

`ButterflySweep/.temp/` 中已纳入版本管理的 C/H/Python 文件是现有构建使用的离线测试输入，应与源码一起保留。生成的可执行文件、DLL、测试数据和日志不提交。

## 验证范围

0.5.5 已通过完整离线回归及发布包校验；本次发布未安装或进行游戏内操作。两轮后等待/新目标出现恢复、完整实机循环收益、特殊个体保护正例及导出按钮操作仍需分别验收。

## 许可与来源

插件采用 **AGPL-3.0-only**，见 [LICENSE](LICENSE)。SDK 来源为 [CabbirdAP/Cabbird 的 v1.2.0 标签](https://github.com/CabbirdAP/Cabbird/tree/v1.2.0)，说明见 [NOTICE.md](NOTICE.md)。
