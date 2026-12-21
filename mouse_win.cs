// Lado Windows do mouse (iniciado pelo jogar.sh). Clicar na janela do DOOM prende
// o cursor no centro dela; trocar de janela (Alt+Tab ou tecla Windows) solta. O Esc
// nao solta, porque e o menu do jogo. Cada movimento sai como uma linha "dx dy" na
// saida padrao, que o wsl.c le.
using System;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

public static class DoomMouse
{
    struct Point { public int x, y; }
    struct Rect { public int left, top, right, bottom; }

    [DllImport("user32.dll")] static extern bool SetProcessDPIAware();
    [DllImport("winmm.dll")] static extern uint timeBeginPeriod(uint ms);
    [DllImport("user32.dll")] static extern bool GetCursorPos(out Point p);
    [DllImport("user32.dll")] static extern bool SetCursorPos(int x, int y);
    [DllImport("user32.dll")] static extern short GetAsyncKeyState(int key);
    [DllImport("user32.dll")] static extern IntPtr GetForegroundWindow();
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr w, out Rect r);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(IntPtr w, out uint pid);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    static extern int GetWindowText(IntPtr w, StringBuilder s, int max);

    const int LeftButton = 1;
    const int TitleBar = 80;    // topo da janela: o clique ali nao captura

    static bool IsDoom(IntPtr w)
    {
        var title = new StringBuilder(64);
        GetWindowText(w, title, 64);
        if (!title.ToString().StartsWith("DOOM (")) return false;
        uint pid;
        GetWindowThreadProcessId(w, out pid);
        try { return Process.GetProcessById((int) pid).ProcessName == "msrdc"; }
        catch (ArgumentException) { return false; }
    }

    static void Send(int dx, int dy)
    {
        Console.Out.Write(dx + " " + dy + "\n");
        Console.Out.Flush();    // falha quando o jogo fecha, e o programa termina
    }

    public static void Run()
    {
        bool captured = false, wasDown = false, doom = false;
        IntPtr last = IntPtr.Zero;
        var alive = Stopwatch.StartNew();

        SetProcessDPIAware();
        // le o mouse a cada 1 ms, e nao a cada 5 ou mais: o giro fica mais regular
        timeBeginPeriod(1);
        try
        {
            Send(0, 0);
            for (;; Thread.Sleep(1))
            {
                if (alive.ElapsedMilliseconds > 1000) { Send(0, 0); alive.Restart(); }

                IntPtr w = GetForegroundWindow();
                if (w != last) { last = w; doom = IsDoom(w); }
                bool down = (GetAsyncKeyState(LeftButton) & 0x8000) != 0;
                bool clicked = down && !wasDown;
                wasDown = down;
                if (!doom) { captured = false; continue; }

                Rect r;
                Point p;
                if (!GetWindowRect(w, out r) || !GetCursorPos(out p)) continue;
                int x = (r.left + r.right) / 2, y = (r.top + r.bottom) / 2;

                if (captured)
                {
                    if (p.x == x && p.y == y) continue;
                    SetCursorPos(x, y);
                    Send(p.x - x, p.y - y);
                }
                else if (clicked && p.x > r.left && p.x < r.right
                         && p.y > r.top + TitleBar && p.y < r.bottom)
                {
                    captured = true;
                    SetCursorPos(x, y);
                }
            }
        }
        catch (System.IO.IOException) { }
    }
}
