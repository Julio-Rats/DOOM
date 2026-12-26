// Lado Windows do mouse (iniciado pelo jogar.sh). O cursor fica preso no
// centro da janela do jogo sempre que ela esta ativa. Trocar de janela (Alt+Tab ou
// tecla Windows) solta, e voltar prende de novo. Voltar com um clique na barra de
// titulo nao prende, para dar para mover ou fechar a janela; um clique na imagem
// prende. Com o jogo em janela, o menu (Esc) tambem solta, e fechar o menu prende:
// o wsl.c avisa pela entrada padrao, com "1" (solta) ou "0" (prende). Cada
// movimento sai como uma linha "dx dy" na saida padrao, que o wsl.c le.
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
    const bool Auto = true;     // prende sozinho? false: so com clique
    const int TitleBar = 80;    // topo da janela: o clique ali nao captura

    static volatile bool menu;  // o menu do jogo soltou o mouse?
    static string name;         // titulo da janela deste jogo

    static void ReadMenu()
    {
        var input = Console.OpenStandardInput();
        int c;
        while ((c = input.ReadByte()) >= 0)
            if (c == '0' || c == '1') menu = c == '1';
        // a entrada fechou: o jogo acabou. So a falha do Send nao basta, porque se o
        // wsl.exe for encerrado a forca ela nao vem, e o programa ficaria aberto
        Environment.Exit(0);
    }

    static bool IsDoom(IntPtr w)
    {
        var title = new StringBuilder(64);
        GetWindowText(w, title, 64);
        if (!title.ToString().StartsWith(name + " (")) return false;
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

    public static void Run(string title)
    {
        name = title;
        bool captured = false, wasDown = false, doom = false;
        bool enter = false;     // o jogo acabou de virar a janela ativa?
        int cx = 0, cy = 0;     // centro da janela na ultima leitura
        IntPtr last = IntPtr.Zero;
        var alive = Stopwatch.StartNew();

        var reader = new Thread(ReadMenu);
        reader.IsBackground = true;
        reader.Start();

        SetProcessDPIAware();
        // le o mouse a cada 1 ms, e nao a cada 5 ou mais: o giro fica mais regular
        timeBeginPeriod(1);
        try
        {
            Send(0, 0);
            for (;; Thread.Sleep(1))
            {
                bool second = alive.ElapsedMilliseconds > 1000;
                if (second) { Send(0, 0); alive.Restart(); }

                IntPtr w = GetForegroundWindow();
                bool down = (GetAsyncKeyState(LeftButton) & 0x8000) != 0;
                // o titulo pode chegar depois da janela: confere de novo
                if (w != last || (second && !doom))
                {
                    last = w;
                    doom = IsDoom(w);
                    enter = Auto && doom && !down;
                }
                bool clicked = down && !wasDown;
                wasDown = down;
                if (!doom) { captured = false; continue; }
                if (menu)
                {
                    // ao fechar o menu, prende de novo
                    enter = Auto || enter || captured;
                    captured = false;
                    continue;
                }

                Rect r;
                Point p;
                if (!GetWindowRect(w, out r) || !GetCursorPos(out p)) continue;
                int x = (r.left + r.right) / 2, y = (r.top + r.bottom) / 2;

                if (captured && (x != cx || y != cy))
                {
                    // a janela mudou de lugar ou de tamanho (tela cheia, por
                    // exemplo): so recentraliza, para a visao nao girar
                    SetCursorPos(x, y);
                }
                else if (captured)
                {
                    if (p.x == x && p.y == y) continue;
                    SetCursorPos(x, y);
                    Send(p.x - x, p.y - y);
                }
                else if ((enter && !down) || (clicked && p.x > r.left && p.x < r.right
                                   && p.y > r.top + TitleBar && p.y < r.bottom))
                {
                    enter = false;
                    captured = true;
                    SetCursorPos(x, y);
                }
                cx = x;
                cy = y;
            }
        }
        catch (System.IO.IOException) { }
    }
}
