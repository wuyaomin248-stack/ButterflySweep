# 15 点巡回路线

**地图 100 · 15 点 · 每点停留 5 秒 / 加载 5 秒**，与 0.6.1 官服版安装包附带路线一致。

[下载路线 JSON](config-route-settings.json) · [查看坐标 CSV](coordinates.csv)

## 导入

1. 停用普通蝶清场，或退出游戏。
2. 备份自己的路线，将下载的 `config-route-settings.json` 放入实际 Cabbird 资源目录下的 `config/plugins/local.butterfly-sweep/`。
3. 启用插件，在“巡回”页核对 **15 点、5 秒 / 5 秒**，并进入地图 **100**。
4. **下坐骑，收回所有已召出的随从奇波**，先“开始持续清理”，再“开始循环（两轮后等目标）”。

**保留自己的路线：只更新 `plugins`，跳过 `config`。** 手动移动前先停止。

JSON 用于导入，CSV 仅供查看；两者点位顺序和坐标一致。两轮后原地等新普通目标属正常状态，路线不保证刷新、闪光或收益。[使用教程](../docs/QUICKSTART.zh-CN.md)
