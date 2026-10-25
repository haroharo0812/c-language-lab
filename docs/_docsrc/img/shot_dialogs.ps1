# メニューから開くダイアログを撮る (説明書用)。
#   pwsh -File shot_dialogs.ps1 -Exe <exe> -Out <フォルダ> -Cmds 205:dlg_about,200:dlg_save
# メインウィンドウへ WM_COMMAND を送り、開いたダイアログ (#32770) を PrintWindow で保存して終了させる。
param([string]$Exe, [string]$Out, [string]$Cmds)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type -TypeDefinition @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class D {
    public delegate bool EnumProc(IntPtr h, IntPtr l);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc f, IntPtr l);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern int GetClassNameW(IntPtr h, StringBuilder s, int n);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
    [DllImport("user32.dll")] public static extern bool PostMessageW(IntPtr h, int m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint f);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
    public struct RECT { public int L, T, R, B; }
    public static IntPtr FindDialog(uint pid) {
        IntPtr found = IntPtr.Zero;
        EnumWindows((h, l) => {
            uint p; GetWindowThreadProcessId(h, out p);
            if (p == pid && IsWindowVisible(h)) {
                var sb = new StringBuilder(64); GetClassNameW(h, sb, 64);
                if (sb.ToString() == "#32770") { found = h; return false; }
            }
            return true;
        }, IntPtr.Zero);
        return found;
    }
}
'@
function Save([IntPtr]$h, [string]$path) {
    $r = New-Object D+RECT; [D]::GetWindowRect($h, [ref]$r) | Out-Null
    $bmp = New-Object System.Drawing.Bitmap(($r.R - $r.L), ($r.B - $r.T))
    $g = [System.Drawing.Graphics]::FromImage($bmp); $hdc = $g.GetHdc()
    [D]::PrintWindow($h, $hdc, 2) | Out-Null; $g.ReleaseHdc($hdc); $g.Dispose()
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose(); "saved $path"
}
foreach ($c in $Cmds.Split(',')) {
    $id, $name = $c.Split(':')
    $p = Start-Process $Exe -PassThru
    for ($i = 0; $i -lt 50 -and $p.MainWindowHandle -eq 0; $i++) { Start-Sleep -Milliseconds 200; $p.Refresh() }
    Start-Sleep -Milliseconds 800
    [D]::PostMessageW($p.MainWindowHandle, 0x0111, [IntPtr][int]$id, [IntPtr]::Zero) | Out-Null
    $dlg = [IntPtr]::Zero
    for ($i = 0; $i -lt 40 -and $dlg -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 250; $dlg = [D]::FindDialog([uint32]$p.Id) }
    Start-Sleep -Milliseconds 1500
    if ($dlg -ne [IntPtr]::Zero) { Save $dlg (Join-Path $Out "$name.png") } else { "not found: $name" }
    $p.Kill(); $p.WaitForExit()
}
