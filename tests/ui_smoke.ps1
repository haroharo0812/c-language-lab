# UI smoke test: drive the real form with Win32 messages (same as a user clicking)
#   pwsh -File tests\ui_smoke.ps1
param([string]$Exe = "$PSScriptRoot\..\bin\CLangLab.exe")
$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @'
using System;
using System.Text;
using System.Runtime.InteropServices;
public static class W {
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr h, int id);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr h, int msg, IntPtr wp, string lp);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr h, int msg, IntPtr wp, IntPtr lp);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr h, int msg, IntPtr wp, StringBuilder lp);
    public static string Text(IntPtr h) {
        int n = (int)SendMessageW(h, 0x000E /*WM_GETTEXTLENGTH*/, IntPtr.Zero, IntPtr.Zero);
        var sb = new StringBuilder(n + 1);
        SendMessageW(h, 0x000D /*WM_GETTEXT*/, (IntPtr)(n + 1), sb);
        return sb.ToString();
    }
}
'@
# control IDs (src/app.c)
$IDC_LIST = 100; $IDC_PARAM = 104; $IDC_RUN = 105; $IDC_RESET = 106; $IDC_OUT = 110
$WM_SETTEXT = 0x000C; $WM_COMMAND = 0x0111; $BM_CLICK = 0x00F5; $LB_SETCURSEL = 0x0186; $LB_GETCOUNT = 0x018B
$fail = 0
function Check($name, $cond) { if ($cond) { "  OK  $name" } else { "  NG  $name"; $script:fail++ } }

$p = Start-Process $Exe -ArgumentList '--lesson', 'string' -PassThru
try {
    for ($i = 0; $i -lt 50 -and $p.MainWindowHandle -eq 0; $i++) { Start-Sleep -Milliseconds 200; $p.Refresh() }
    $wnd = $p.MainWindowHandle
    Check 'window appeared' ($wnd -ne 0)
    $param = [W]::GetDlgItem($wnd, $IDC_PARAM); $out = [W]::GetDlgItem($wnd, $IDC_OUT)
    $list = [W]::GetDlgItem($wnd, $IDC_LIST)
    Check 'controls found' ($param -ne 0 -and $out -ne 0 -and $list -ne 0)
    Check 'started on --lesson string and ran it' ([W]::Text($out) -match '"Hello"')

    [W]::SendMessageW($param, $WM_SETTEXT, [IntPtr]::Zero, '日本語C') | Out-Null
    [W]::SendMessageW([W]::GetDlgItem($wnd, $IDC_RUN), $BM_CLICK, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
    $t = [W]::Text($out)
    Check 'Run button: strlen = 10 bytes for 日本語C' ($t -match 'strlen\(s\) = 10')
    Check 'Run button: 4 UTF-8 characters' ($t -match 'UTF-8 の文字数 = 4')

    [W]::SendMessageW([W]::GetDlgItem($wnd, $IDC_RESET), $BM_CLICK, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
    Check 'Reset button restores default' ([W]::Text($param) -eq 'Hello')

    Check 'list has 20 lessons' ([int][W]::SendMessageW($list, $LB_GETCOUNT, [IntPtr]::Zero, [IntPtr]::Zero) -eq 20)
    function Select-Lesson($i) {
        [W]::SendMessageW($list, $LB_SETCURSEL, [IntPtr]$i, [IntPtr]::Zero) | Out-Null
        $wp = [IntPtr](($script:IDC_LIST) -bor (1 -shl 16))      # LBN_SELCHANGE
        [W]::SendMessageW($wnd, $WM_COMMAND, $wp, $list) | Out-Null
    }
    Select-Lesson 15
    Check 'select setjmp lesson -> catches error' ([W]::Text($out) -match '例外を捕まえた')
    [W]::SendMessageW($param, $WM_SETTEXT, [IntPtr]::Zero, '4') | Out-Null
    [W]::SendMessageW([W]::GetDlgItem($wnd, $IDC_RUN), $BM_CLICK, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
    Check 'setjmp with divisor 4 -> 25' ([W]::Text($out) -match '成功: 結果 = 25')
    Select-Lesson 4
    Check 'struct lesson shows sizeof 24' ([W]::Text($out) -match 'sizeof = 24')
    Select-Lesson 19
    Check 'win32 lesson counts real messages' ([W]::Text($out) -match 'WM_PAINT\s+\d+')
    $before = [int]([regex]::Match([W]::Text($out), '合計\s+(\d+)').Groups[1].Value)
    Start-Sleep -Milliseconds 1500
    [W]::SendMessageW([W]::GetDlgItem($wnd, $IDC_RUN), $BM_CLICK, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
    $after = [int]([regex]::Match([W]::Text($out), '合計\s+(\d+)').Groups[1].Value)
    Check "message count grows ($before -> $after)" ($after -gt $before)
}
finally {
    if (-not $p.HasExited) { $p.CloseMainWindow() | Out-Null; Start-Sleep -Milliseconds 500 }
    Check 'closes cleanly' ($p.HasExited)
    if (-not $p.HasExited) { $p.Kill() }
}
"UI smoke: failed $fail"
exit $fail
