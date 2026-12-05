# 15 点巡回路线

这份路线为用户允许公开的当前保存路线，与 0.5.9 安装包中的路线逐字节相同。

| 项目 | 值 |
| --- | --- |
| 地图 ID | 100 |
| 点位数 | 15 |
| 每点停留 | 5 秒 |
| 每点加载等待 | 5 秒 |
| 格式 | route-settings schema v1 |

- [config-route-settings.json](config-route-settings.json)：完整可导入路线，包含地图、访问顺序、XYZ 与时间设置。
- [coordinates.csv](coordinates.csv)：一行一个点，列为 `index,mapId,x,y,z,staySeconds,loadSeconds`，用于 Excel 或文本查看；不作为导入文件。

## 导入路线

1. 在 Cabbird 中停用普通蝶清场，或正常退出游戏。
2. 备份自己的 `config/plugins/local.butterfly-sweep/config-route-settings.json`。
3. 下载这里的 JSON，保持文件名 `config-route-settings.json`，放入自己实际使用的 Cabbird 资源目录的 `config/plugins/local.butterfly-sweep/`。
4. 启用插件，在“巡回”页确认 15 个点以及停留/加载时间；当前地图需为 100。
5. 加载路线不会自动开始动作。需要各点清理时，先开始持续清理，再开始循环；要手动移动，先停止。

已有自己的路线且不想替换时，只更新安装包的 `plugins/`，跳过 `config/`。

## 数据说明

JSON 保持原始浮点坐标；CSV 由同一 JSON 按访问顺序生成，读取后逐项核对坐标数值一致。此目录仅包含路线和说明，不包含账号、日志或每日击杀统计。路线坐标不代表目标刷新、闪光重抽或收益保证。
