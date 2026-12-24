# Run from an x64 Visual Studio development shell with Ninja and vcpkg.
# Pass two matched SDKs. This script never starts or installs OpenCPN.
param(
  [Parameter(Mandatory)][string]$Tides,
  [Parameter(Mandatory)][string]$Toolchain,
  [Parameter(Mandatory)][string]$Output,
  [Parameter(Mandatory)][string[]]$WxRoot,
  [Parameter(Mandatory)][string[]]$WxLib,
  [Parameter(Mandatory)][string[]]$Api,
  [Parameter(Mandatory)][string[]]$ImportLibrary
)
$ErrorActionPreference = 'Stop'
function Invoke-Checked([string]$Program, [string[]]$Arguments) {
  & $Program @Arguments
  if ($LASTEXITCODE -ne 0) { throw "$Program failed ($LASTEXITCODE)" }
}
if ($env:VSCMD_ARG_TGT_ARCH -ne 'x64') {throw 'Use the x64 developer shell'}
if (Test-Path $Output) {throw 'Select a fresh output path'}
foreach ($pair in @('WxRoot','WxLib','Api','ImportLibrary')) {
  if ((Get-Variable $pair -ValueOnly).Length -ne 2) {throw "Provide two $pair entries"}
}
$Output = (New-Item -Type Directory $Output).FullName
$oldPath = $env:PATH
$homeDir = (New-Item -Type Directory "$Output\profile").FullName
$env:HOME = $env:USERPROFILE = $env:APPDATA = $env:LOCALAPPDATA = $homeDir
$env:OCPN_TEST_HOMEDIR = $env:OPENCPN_PLUGIN_DIRS = $homeDir
$common = @('-G','Ninja','-DCMAKE_BUILD_TYPE=Release','-DBUILD_TESTING=ON')
$guest = "$Output\tides"
Invoke-Checked cmake (@('-S','independent/zOfflineTides','-B',$guest,"-DTIDES=$Tides",
    "-DCMAKE_TOOLCHAIN_FILE=$Toolchain",'-DVCPKG_TARGET_TRIPLET=x64-windows-static-md') + $common)
Invoke-Checked cmake @('--build',$guest)
Invoke-Checked ctest @('--test-dir',$guest,'--output-on-failure')
Invoke-Checked cmake (@('-S','independent/sdk','-B',"$Output\sdk") + $common)
Invoke-Checked cmake @('--build',"$Output\sdk")
Invoke-Checked ctest @('--test-dir',"$Output\sdk",'--output-on-failure')
Copy-Item "$Output\sdk\zPosition.ocpnmod" $guest
$original = (Get-FileHash "$guest\zOfflineTides.ocpnmod").Hash
Get-FileHash "$guest\*.ocpnmod" | Format-Table -AutoSize
foreach ($file in Get-ChildItem "$guest\*.ocpnmod") {
  $deps = & dumpbin /dependents $file.FullName
  if ($LASTEXITCODE -ne 0 -or $deps -match 'wxmsw|wxbase|opencpn') {throw "Check dependencies for $file"}
  $deps
  Invoke-Checked dumpbin @('/exports',$file.FullName)
}
foreach ($i in 0,1) {
  $env:PATH = "$($WxLib[$i]);$oldPath"
  $build = "$Output\host$i"
  Invoke-Checked cmake (@('-S','independent/host','-B',$build,
      "-DOPENCPN_API_DIR=$($Api[$i])","-DOPENCPN_IMPORT_LIBRARY=$($ImportLibrary[$i])",
      "-DwxWidgets_ROOT_DIR=$($WxRoot[$i])","-DwxWidgets_LIB_DIR=$($WxLib[$i])",
      '-DwxWidgets_CONFIGURATION=mswu',"-DTIDE_TEST_DIR=$guest") + $common)
  Invoke-Checked cmake @('--build',$build)
  Invoke-Checked ctest @('--test-dir',$build,'--output-on-failure')
  if ((Get-FileHash "$guest\zOfflineTides.ocpnmod").Hash -ne $original) {throw 'Module changed'}
}
$env:PATH = $oldPath
