// Adapta o DOOM original ao WSL sem alterar o codigo dele (o jogar.sh carrega
// esta biblioteca com LD_PRELOAD).
//
// Imagem: o jogo entrega 640x400, e aqui a imagem e ampliada para o tamanho
// atual da janela, inclusive maximizada.
//
// Mouse: o jogo recentraliza o ponteiro a cada tique com XWarpPointer, mas no
// WSLg o ponteiro real nao acompanha. Quem prende o cursor e o mouse_win.cs, no
// Windows, que manda os deslocamentos por DOOM_MOUSE_FD. Sem ele, vale o
// ponteiro do X, e perto da borda da janela a visao continua virando.
// O jogo so considera o ultimo movimento de cada tique: por isso eles sao
// somados aqui e entregues em um unico evento por tique. So o movimento
// horizontal conta: o vertical faria o personagem andar.
//
// Linux sem WSL: nao ha o mouse_win.cs. Aqui mesmo, a cada tique, o ponteiro
// da janela do Xephyr e lido e devolvido ao centro. O mouse fica
// preso enquanto a janela esta em foco; trocar de janela solta, e voltar prende
// de novo. Voltar clicando na barra de titulo nao prende.
// DOOM_MOUSE_MODE=wsl ou linux escolhe o modo a mao; sem ela, o modo vem do
// /proc/version.
//
// Menu: com o jogo em janela, abrir o menu (Esc) solta o mouse e mostra a seta,
// para dar para mover a janela. Fechar o menu prende de novo. O mouse_win.cs e
// avisado por DOOM_MENU_FD. Em tela cheia o mouse continua preso.
//
// Tiro: o jogo le errado o botao esquerdo. Mover o mouse com ele pressionado
// cancela o tiro, e solta-lo ainda conta como pressionado. Por isso o botao
// tambem aciona a tecla de tiro padrao (Ctrl), e o evento de soltar e corrigido.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <sys/stat.h>
#include <unistd.h>
#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/cursorfont.h>
#include <X11/keysym.h>
#include <X11/extensions/XShm.h>

#define OURS 0xD00D // marca os movimentos criados aqui

static int sumx;         // movimento ainda nao entregue ao jogo
static int gamex;        // posicao que o jogo conhece (ele parte de 0)
static int midx;         // centro da janela, na escala do jogo
static int lastx;        // ultima posicao do ponteiro do X
static int started;      // lastx ja vale?
static int ticked;       // comecou um novo tique?
static int helper;       // o mouse_win.cs esta mandando os movimentos?
static int captured;     // Linux sem WSL: o mouse esta preso na janela?
static int released;     // o menu soltou o mouse?
static Window game;      // janela do jogo
static unsigned buttons; // botoes pressionados
static int winw, winh;   // tamanho atual da janela

// se o pipe nao chegou ate aqui, esquece o numero dele: o jogo o usaria para um
// arquivo dele, como o WAD, e o mouse leria o WAD inteiro
static void check_pipe(const char *name)
{
    char *s = getenv(name);
    struct stat st;

    if (s && (fstat(atoi(s), &st) || !S_ISFIFO(st.st_mode)))
        unsetenv(name);
}

// roda antes do jogo. Tirar o LD_PRELOAD evita que os programas de 64 bits
// abertos pelo jogo tentem carregar isto
__attribute__((constructor)) static void init(void)
{
    unsetenv("LD_PRELOAD");
    check_pipe("DOOM_MOUSE_FD");
    check_pipe("DOOM_MENU_FD");
}

static Window find(Display *d, Window w, const char *title)
{
    char *name = NULL;
    Window root, parent, *kids = NULL, found = None;
    unsigned n = 0, i;

    if (XFetchName(d, w, &name) && name)
    {
        int match = !strcmp(name, title);
        XFree(name);
        if (match)
            return w;
    }
    if (!XQueryTree(d, w, &root, &parent, &kids, &n))
        return None;
    for (i = 0; i < n && !found; i++)
        found = find(d, kids[i], title);
    if (kids)
        XFree(kids);
    return found;
}

static Display *host; // tela do WSLg, onde fica a janela do Xephyr
static Window hostwin;
static Cursor hidden, arrow; // sem seta (jogando) e com seta (menu)

// pede ao gerenciador de janelas para por o jogo em tela cheia, no monitor em que
// a janela abriu. A imagem se ajusta sozinha ao novo tamanho (XShmPutImage).
static void fullscreen(void)
{
    XEvent e;

    memset(&e, 0, sizeof(e));
    e.xclient.type = ClientMessage;
    e.xclient.window = hostwin;
    e.xclient.message_type = XInternAtom(host, "_NET_WM_STATE", False);
    e.xclient.format = 32;
    e.xclient.data.l[0] = 1; // liga
    e.xclient.data.l[1] = XInternAtom(host, "_NET_WM_STATE_FULLSCREEN", False);
    e.xclient.data.l[3] = 1; // pedido de um programa comum
    XSendEvent(host, DefaultRootWindow(host), False,
               SubstructureRedirectMask | SubstructureNotifyMask, &e);
}

// acha a janela do Xephyr e esconde a seta sobre ela. O WSLg ignora um cursor
// vazio e mostra a seta dele, entao o cursor tem um unico pixel.
static void init_host(void)
{
    static int tried;
    static char dot[32] = {1};
    Pixmap bits;
    XColor black;

    if (tried)
        return;
    tried = 1;
    host = XOpenDisplay(getenv("DOOM_HOST_DISPLAY"));
    if (host) // com dois jogos abertos, cada janela tem um titulo (jogar.sh)
        hostwin = find(host, DefaultRootWindow(host), getenv("DOOM_TITULO") ? getenv("DOOM_TITULO") : "DOOM");
    if (!hostwin)
        return;
    memset(&black, 0, sizeof(black));
    bits = XCreateBitmapFromData(host, hostwin, dot, 16, 16);
    hidden = XCreatePixmapCursor(host, bits, bits, &black, &black, 0, 0);
    arrow = XCreateFontCursor(host, XC_left_ptr);
    XDefineCursor(host, hostwin, hidden);
    XFreePixmap(host, bits);
    if (getenv("DOOM_FULLSCREEN"))
        fullscreen();
    XSync(host, False);
}

// a janela esta em tela cheia agora?
static int is_fullscreen(void)
{
    Atom type, *state = NULL;
    Atom full = XInternAtom(host, "_NET_WM_STATE_FULLSCREEN", False);
    int format, found = 0;
    unsigned long n = 0, left, i;

    if (XGetWindowProperty(host, hostwin, XInternAtom(host, "_NET_WM_STATE", False),
                           0, 64, False, XA_ATOM, &type, &format, &n, &left,
                           (unsigned char **)&state) != Success || !state)
        return 0;
    if (type == XA_ATOM && format == 32)
        for (i = 0; i < n; i++)
            found |= state[i] == full;
    XFree(state);
    return found;
}

// solta o mouse quando o menu abre e prende quando ele fecha
static void check_menu(void)
{
    static int *menu, tried, open;
    char *fd = getenv("DOOM_MENU_FD");
    int now;

    if (!tried)
    {
        tried = 1;
        menu = dlsym(RTLD_DEFAULT, "menuactive"); // variavel do jogo
        if (!menu)
            fprintf(stderr, "wsl.c: o jogo nao exporta menuactive, o menu nao "
                            "solta o mouse (recompile com o Makefile)\n");
    }
    init_host();
    if (!menu || !hostwin || !*menu == !open)
        return;
    open = !!*menu;
    now = open && !is_fullscreen();
    if (now == released)
        return;
    released = now;
    XDefineCursor(host, hostwin, released ? arrow : hidden);
    XFlush(host);
    // se o mouse_win.cs ja fechou, a escrita so falha: o jogo ignora o SIGPIPE
    if (fd && atoi(fd) >= 0 && write(atoi(fd), released ? "1" : "0", 1) != 1)
        unsetenv("DOOM_MENU_FD");
}

// a janela do Xephyr esta em foco? (para nao girar com o jogo em segundo plano)
static int focused(void)
{
    Window focus, w, root, parent, *kids;
    unsigned n;
    int revert;

    if (!hostwin)
        return 1;
    XGetInputFocus(host, &focus, &revert);
    if (focus == PointerRoot) // foco segue o mouse
        return 1;
    // o gerenciador de janelas pode dar o foco a moldura em volta da janela
    for (w = hostwin; w; w = parent)
    {
        if (w == focus)
            return 1;
        if (!XQueryTree(host, w, &root, &parent, &kids, &n))
            return 0;
        if (kids)
            XFree(kids);
        if (parent == root) // a raiz e a tela inteira, nao a janela
            return 0;
    }
    return 0;
}

// 1 no Linux sem WSL, 0 no WSL
static int native(void)
{
    static int mode = -1;
    char *m, version[256] = "";
    FILE *f;

    if (mode >= 0)
        return mode;
    m = getenv("DOOM_MOUSE_MODE");
    if (m && (!strcmp(m, "linux") || !strcmp(m, "wsl")))
        return mode = !strcmp(m, "linux");
    if ((f = fopen("/proc/version", "r")))
    {
        if (!fgets(version, sizeof(version), f))
            version[0] = 0;
        fclose(f);
    }
    return mode = !strstr(version, "icrosoft") && !getenv("WSL_DISTRO_NAME");
}

// leva o ponteiro ao centro da janela do Xephyr. Chama o XWarpPointer da Xlib:
// o daqui, mais abaixo, e o que o jogo usa.
static void center_pointer(int width, int height)
{
    static int (*warp)(Display *, Window, Window, int, int, unsigned, unsigned, int, int);

    if (!warp)
        warp = (int (*)(Display *, Window, Window, int, int, unsigned, unsigned, int, int))dlsym(RTLD_NEXT, "XWarpPointer");
    warp(host, None, hostwin, 0, 0, 0, 0, width / 2, height / 2);
    XFlush(host);
}

#define AUTO_CAPTURE 1 // prende sozinho? 0: so com clique

static void capture(void);

// Linux sem WSL: soma quanto o ponteiro andou e o devolve ao centro
static void read_pointer(void)
{
    static int infocus; // a janela ja estava em foco?
    static int menu;    // o menu soltou o mouse, que estava preso?
    Window root, child;
    XWindowAttributes a;
    int rx, ry, x, y;
    unsigned mask;

    init_host();
    if (!hostwin || !focused())
    {
        captured = infocus = 0;
        return;
    }
    if (released)
    {
        menu |= captured;
        captured = infocus = 0;
        return;
    }
    if (!infocus)
    {
        // o clique que fechou o menu ainda esta pressionado: espera soltar
        if (menu && XQueryPointer(host, hostwin, &root, &child, &rx, &ry, &x, &y, &mask) &&
            (mask & Button1Mask))
            return;
        infocus = 1;
        if ((AUTO_CAPTURE || menu) &&
            XQueryPointer(host, hostwin, &root, &child, &rx, &ry, &x, &y, &mask) &&
            !(mask & Button1Mask))
            capture();
        menu = 0;
    }
    if (!captured || !XGetWindowAttributes(host, hostwin, &a) ||
        !XQueryPointer(host, hostwin, &root, &child, &rx, &ry, &x, &y, &mask))
        return;
    if (x == a.width / 2 && y == a.height / 2)
        return;
    sumx += x - a.width / 2;
    center_pointer(a.width, a.height);
}

// Linux sem WSL: o clique prende o mouse, ja no centro da janela
static void capture(void)
{
    XWindowAttributes a;

    init_host();
    if (captured || released || !hostwin || !XGetWindowAttributes(host, hostwin, &a))
        return;
    captured = 1;
    center_pointer(a.width, a.height);
}

int XShmPutImage(Display *d, Drawable win, GC gc, XImage *src, int sx, int sy,
                 int dx, int dy, unsigned w, unsigned h, Bool send)
{
    static Bool (*put)(Display *, Drawable, GC, XImage *, int, int, int, int,
                       unsigned, unsigned, Bool);
    static XShmSegmentInfo shm;
    static XImage *big;
    static int outw, outh, left, top;
    XWindowAttributes root, a;
    int x, y, from, last = -1;

    if (!put)
        put = dlsym(RTLD_NEXT, "XShmPutImage");
    init_host();
    XGetWindowAttributes(d, DefaultRootWindow(d), &root);
    if (!big || root.width != winw || root.height != winh)
    {
        winw = root.width;
        winh = root.height;
        XGetWindowAttributes(d, win, &a);
        XMoveResizeWindow(d, win, 0, 0, winw, winh);
        if (big)
        {
            XShmDetach(d, &shm);
            XSync(d, False);
            shmdt(shm.shmaddr);
            big->data = NULL;
            XDestroyImage(big);
        }
        big = XShmCreateImage(d, a.visual, 8, ZPixmap, NULL, &shm, winw, winh);
        if (!big)
            exit(1);
        shm.shmid = shmget(IPC_PRIVATE, big->bytes_per_line * winh, IPC_CREAT | 0600);
        shm.shmaddr = big->data = shmat(shm.shmid, NULL, 0);
        if (shm.shmaddr == (char *)-1)
            exit(1);
        shm.readOnly = False;
        XShmAttach(d, &shm);
        XSync(d, False);
        shmctl(shm.shmid, IPC_RMID, NULL); // some sozinha quando o jogo sair
        memset(big->data, 0, big->bytes_per_line * winh);

        // maior tamanho que cabe na janela mantendo a proporcao
        outw = winw;
        outh = winw * src->height / src->width;
        if (outh > winh)
        {
            outh = winh;
            outw = winh * src->width / src->height;
        }
        left = (winw - outw) / 2;
        top = (winh - outh) / 2;
    }
    for (y = 0; y < outh; y++)
    {
        char *out = big->data + (top + y) * big->bytes_per_line + left;
        char *in;

        from = y * src->height / outh;
        in = src->data + from * src->bytes_per_line;
        if (from == last)
            memcpy(out, out - big->bytes_per_line, outw);
        else
            for (x = 0; x < outw; x++)
                out[x] = in[x * src->width / outw];
        last = from;
    }
    return put(d, win, gc, big, 0, 0, 0, 0, winw, winh, send);
}

// soma os deslocamentos que o mouse_win.cs mandou
static void read_helper(void)
{
    static int fd = -2;
    static char line[64];
    static int len;
    char c;
    int n, dx, dy;

    if (fd == -2)
    {
        char *s = getenv("DOOM_MOUSE_FD");
        fd = s ? atoi(s) : -1;
        if (fd >= 0)
            fcntl(fd, F_SETFL, O_NONBLOCK);
    }
    if (fd < 0)
        return;
    while ((n = read(fd, &c, 1)) == 1)
    {
        if (c != '\n')
        {
            if (len < (int)sizeof(line) - 1)
                line[len++] = c;
            continue;
        }
        line[len] = 0;
        len = 0;
        if (sscanf(line, "%d %d", &dx, &dy) != 2)
            continue;
        if (!helper)
            sumx = 0;
        helper = 1;
        sumx += dx;
    }
    if (n == 0) // o programa terminou: volta ao ponteiro do X
    {
        close(fd);
        fd = -1;
        helper = started = 0;
    }
}

// aplica a sensibilidade (DOOM_MOUSE_SENS, em %) sem perder as fracoes.
// No jogo original o menu quase nao muda a velocidade: do nivel 0 ao 9 ela vai
// so de 50% a 140%. Aqui cada nivel muda uns 40%, e o nivel 4 fica como era.
static int scale(int dx)
{
    static const int menu[10] = {25, 35, 48, 65, 90, 125, 170, 235, 325, 450};
    static int percent, *level;
    static double rest;
    int out;

    if (!percent)
    {
        char *s = getenv("DOOM_MOUSE_SENS");
        percent = s ? atoi(s) : 100;
        if (percent <= 0)
            percent = 100;
        level = dlsym(RTLD_DEFAULT, "mouseSensitivity"); // variavel do jogo
        if (!level)
            fprintf(stderr, "wsl.c: o jogo nao exporta mouseSensitivity, o menu "
                            "quase nao muda o mouse (recompile com o Makefile)\n");
    }
    // o jogo ainda multiplica por (nivel + 5) / 10: desconta isso
    if (level && *level >= 0 && *level < 10)
        rest += dx * percent / 100.0 * menu[*level] / 100 * 10 / (*level + 5);
    else
        rest += dx * percent / 100.0;
    out = (int)rest;
    rest -= out;
    return out;
}

// o jogo chama isto no comeco de cada tique, antes de ler os eventos
int XPending(Display *d)
{
    static int (*pending)(Display *);
    XEvent e;

    if (!pending)
        pending = (int (*)(Display *))dlsym(RTLD_NEXT, "XPending");
    if (ticked)
    {
        ticked = 0;
        check_menu();
        read_helper();
        if (released) // a seta solta nao mexe no menu
            sumx = 0;
        sumx = scale(sumx);
        if (sumx)
        {
            gamex += sumx;
            sumx = 0;
            // o jogo descarta movimentos exatamente sobre o centro
            if (gamex == midx)
                gamex++;
            memset(&e, 0, sizeof(e));
            e.xmotion.type = MotionNotify;
            e.xmotion.display = d;
            e.xmotion.window = game;
            e.xmotion.subwindow = OURS;
            e.xmotion.x = gamex;
            e.xmotion.state = buttons;
            XPutBackEvent(d, &e);
        }
    }
    return pending(d);
}

int XNextEvent(Display *d, XEvent *e)
{
    static int (*next)(Display *, XEvent *);
    int rc;

    if (!next)
        next = (int (*)(Display *, XEvent *))dlsym(RTLD_NEXT, "XNextEvent");
    rc = next(d, e);
    if (e->type == ButtonPress)
        buttons |= Button1Mask << (e->xbutton.button - 1);
    if (e->type == ButtonPress && native())
        capture();
    if (e->type == ButtonRelease)
        buttons &= ~(Button1Mask << (e->xbutton.button - 1));

    if (e->type == MotionNotify && e->xmotion.subwindow != OURS)
    {
        if (!helper && started && !native())
            sumx += e->xmotion.x - lastx;
        lastx = e->xmotion.x;
        started = 1;
        e->type = Expose; // o jogo ignora; o movimento vai no proximo tique
    }
    else if ((e->type == ButtonPress || e->type == ButtonRelease) && e->xbutton.button == Button1)
    {
        XEvent key; // entregue ao jogo logo depois do evento do botao

        memset(&key, 0, sizeof(key));
        key.xkey.type = e->type == ButtonPress ? KeyPress : KeyRelease;
        key.xkey.display = d;
        key.xkey.window = e->xbutton.window;
        key.xkey.keycode = XKeysymToKeycode(d, XK_Control_L);
        XPutBackEvent(d, &key);

        if (e->type == ButtonRelease) // vira "nenhum botao esquerdo pressionado"
        {
            e->type = ButtonPress;
            e->xbutton.button = 0;
            e->xbutton.state &= ~Button1Mask;
        }
    }
    return rc;
}

// chamada pelo jogo no fim de cada tique, com o centro da janela em (x, y)
int XWarpPointer(Display *d, Window src, Window dst, int sx, int sy,
                 unsigned sw, unsigned sh, int x, int y)
{
    int zone = winw / 10; // 10% da largura em cada lado

    ticked = 1;
    game = dst;
    midx = x;
    if (native())
    {
        read_pointer();
        return 1;
    }
    if (helper || !started || (lastx >= zone && lastx < winw - zone) || !focused())
        return 1;
    if (lastx < zone)
        sumx -= (zone - lastx) / 4;
    else
        sumx += (lastx - (winw - zone)) / 4;
    return 1;
}
