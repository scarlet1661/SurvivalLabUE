# 野外补给箱

两图和试枪背景共用 SM_NorthCase、SM_NorthLid。两件仍用原资源名，毋须重存关卡。箱盖围绕箱体局部的 (32, 0, 58) 转动，打开到 -104°。移动托盘单独挂接。四个拖拽点在两端把手与侧沿。单位为厘米。

在工程根目录用 Blender 5.2 执行以下两步。校验从基准结构和实际托盘的源文件临时生成对照，不依赖旧版 Import 文件。

```powershell
blender -b --factory-startup --python-exit-code 3 -P Tools/FieldCases/case.py -- Saved/FieldCases
blender -b --factory-startup --python-exit-code 3 -P Tools/FieldCases/check.py -- Saved/FieldCases
```

只在重新制作资源时导入。确保两个 uasset 没有其他作者的改动，关闭此工程的编辑器。沿用 [UE 编辑器启动方式](../Trail/README.md) 中的 `$editor` 和 `$project`。分级网格生成需要完整的静态网格子系统。

```powershell
$env:RIDGE_SCENE = "$PWD/Saved/FieldCases/layout.json"
$env:RIDGE_REIMPORT = '1'
try {
    & $editor $project -RenderOffscreen -NoWindow -NoLoadStartupPackages "-ExecutePythonScript=$PWD/Tools/import_field.py" -culture=en -unattended -NoSplash -nop4 -NoSound -d3d11 -NoLiveCoding
    if ($LASTEXITCODE) { throw 'Field import failed' }
} finally {
    Remove-Item Env:RIDGE_REIMPORT,Env:RIDGE_SCENE
}
```

核对 FIELD_IMPORT_OK 2 和两条 FIELD_CASE_LODS。用 `Tools/validate_content.py` 重开复核材质、四级网格和轴心。Weather 在两图分别对比正常距离和最精细模型。Fallen 测试真实路径的拖带、放手、搬移后的格子和阻挡。仅当需要对比历史外形时才在具备旧版场景的电脑运行 preview.py。

地图重建经 `industrial.field_case()` 复用同一对源件，预览和客户端禁止各自维持一套生产模型。
