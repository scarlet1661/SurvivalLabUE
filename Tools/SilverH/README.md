# Silver H · 可选外观

玩家于 2026-12-15 将 [06 行动员](../Trail/) 定为默认。这里保留 Silver H 的源件生成方法，暂缓造型改进。游戏直接读取 Git LFS 中已导入的两个角色。更换 06 或编译工程时无需重做 Silver H。

## 从原件继续

私有原件包中的 `SilverH.blend` 保留独立网格、分区材质、骨架和眼睑形态。`SilverH.glb` 用于导出游戏数据。编辑源文件时另存到单独的制作目录，保留既有参考姿势、骨骼名称和单位。程序化源件由以下步骤产生。

在仓库根目录打开 PowerShell，使用 Blender 5.2。每一步检查退出码。只在制作目录生成文件，不会导入 UE。

```powershell
$bl = 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe'
$env:STUDIO_OUT = Join-Path $PWD ('Saved\SilverH-' + (Get-Date -Format yyyyMMddHHmmss))
$flags = @('-b','--factory-startup','--disable-autoexec','-noaudio','-t','6','--python-exit-code','7')
& $bl @flags -P Tools/SilverH/make.py -- Tailored06 hair gear form clothed
if ($LASTEXITCODE) { throw '建模失败' }
& $bl @flags "$env:STUDIO_OUT/Tailored06.blend" -P Tools/SilverH/finish.py -- APPLY Fitted06
if ($LASTEXITCODE) { throw '材质失败' }
& $bl @flags "$env:STUDIO_OUT/Fitted06.blend" -P Tools/SilverH/rig.py -- Silver06
if ($LASTEXITCODE) { throw '绑定失败' }
& $bl @flags "$env:STUDIO_OUT/Silver06.blend" -P Tools/SilverH/glb.py
if ($LASTEXITCODE) { throw '导出失败' }
```

`audit.py` 与 `eyetest.py` 用于复查变形和眨眼。启用外观前还要在 UE 内核对眼片跟随、头部转动、背包和连续攀爬动作，并复测行动基地的外观切换与重开读回。默认角色、联机训练、AI 和独立医疗人偶均不依赖可选外观。

建模脚本使用 OpenVibeModel 的 `cage.py` 和 `pose_audit.py`，版本及 [MIT 许可](third_party/LICENSE) 与 [06 说明](../Trail/README.md) 一并保留。
