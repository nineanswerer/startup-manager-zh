param([switch]$Test)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
$csc = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
if (!(Test-Path -LiteralPath $csc)) { throw '需要 Windows x64 的 .NET Framework 4.x C# 编译器。' }
New-Item -ItemType Directory -Force out | Out-Null
& $csc /nologo /optimize+ /target:winexe /win32icon:assets\startup.ico /resource:assets\startup.ico,StartupReview.Icon /platform:x64 '/out:out\进阶工具.exe' /r:System.Management.dll /r:System.Windows.Forms.dll /r:System.Drawing.dll advanced\Inventory.cs advanced\Window.cs
if ($LASTEXITCODE) { exit $LASTEXITCODE }
if ($Test) {
    & $csc /nologo /optimize+ /target:exe '/out:out\fixtures.exe' /r:System.Management.dll advanced\Inventory.cs tests\Fixtures.cs
    if ($LASTEXITCODE) { exit $LASTEXITCODE }
    & .\out\fixtures.exe
    exit $LASTEXITCODE
}
