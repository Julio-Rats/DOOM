// Lado Windows dos efeitos sonoros (iniciado pelo som_wsl.c). Le o audio do
// sndserver pela entrada padrao (11025 Hz, estereo, 16 bits) e toca direto no
// Windows. O audio do WSL atrasa uns 120 ms; por aqui o tiro sai junto com o
// clarao. Escreve "ok" na saida padrao quando esta pronto para tocar.
using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;

public static class DoomSom
{
    [StructLayout(LayoutKind.Sequential)]
    struct WaveFormat
    {
        public ushort tag, channels;
        public uint rate, bytesPerSecond;
        public ushort blockAlign, bits, extra;
    }

    [DllImport("winmm.dll")] static extern int waveOutOpen(out IntPtr h, int device, ref WaveFormat f, IntPtr cb, IntPtr inst, int flags);
    [DllImport("winmm.dll")] static extern int waveOutPrepareHeader(IntPtr h, IntPtr hdr, int size);
    [DllImport("winmm.dll")] static extern int waveOutWrite(IntPtr h, IntPtr hdr, int size);
    [DllImport("winmm.dll")] static extern int waveOutReset(IntPtr h);
    [DllImport("winmm.dll")] static extern int waveOutClose(IntPtr h);
    [DllImport("winmm.dll")] static extern uint timeBeginPeriod(uint ms);

    const int Chunk = 512;          // um bloco do sndserver: 128 amostras, 11,6 ms
    const int Buffers = 16;
    const int MaxQueue = 6;         // mais que isso na fila: descarta, para nao atrasar
    const int Prime = 2;            // depois de esvaziar, espera 2 blocos antes de tocar
    const int HeaderSize = 48;      // WAVEHDR em 64 bits
    const int FlagsOffset = 24;     // WAVEHDR.dwFlags
    const int Done = 1, InQueue = 0x10;

    static IntPtr[] headers = new IntPtr[Buffers];
    static bool[] used = new bool[Buffers];

    static int Queued()
    {
        int n = 0;
        for (int i = 0; i < Buffers; i++)
            if (used[i] && (Marshal.ReadInt32(headers[i], FlagsOffset) & Done) == 0)
                n++;
        return n;
    }

    static int Free()
    {
        for (int i = 0; i < Buffers; i++)
            if (!used[i] || (Marshal.ReadInt32(headers[i], FlagsOffset) & Done) != 0)
                return i;
        return -1;
    }

    static bool ReadChunk(Stream input, byte[] data)
    {
        for (int got = 0, n; got < data.Length; got += n)
            if ((n = input.Read(data, got, data.Length - got)) <= 0)
                return false;
        return true;
    }

    public static void Run(bool debug)
    {
        var format = new WaveFormat { tag = 1, channels = 2, rate = 11025, bits = 16, blockAlign = 4, bytesPerSecond = 11025 * 4 };
        IntPtr wave;
        if (waveOutOpen(out wave, -1, ref format, IntPtr.Zero, IntPtr.Zero, 0) != 0)
            return;
        timeBeginPeriod(1);
        for (int i = 0; i < Buffers; i++)
        {
            headers[i] = Marshal.AllocHGlobal(HeaderSize);
            for (int k = 0; k < HeaderSize; k += 4) Marshal.WriteInt32(headers[i], k, 0);
            Marshal.WriteIntPtr(headers[i], 0, Marshal.AllocHGlobal(Chunk));
            Marshal.WriteInt32(headers[i], 8, Chunk);
            waveOutPrepareHeader(wave, headers[i], HeaderSize);
        }

        var input = Console.OpenStandardInput();
        var data = new byte[Chunk];
        var pending = new System.Collections.Generic.Queue<byte[]>();
        int dropped = 0, starved = 0, blocks = 0, queuedSum = 0;
        var clock = System.Diagnostics.Stopwatch.StartNew();

        Console.Out.Write("ok\n");
        Console.Out.Flush();
        while (ReadChunk(input, data))
        {
            int queued = Queued();
            blocks++;
            queuedSum += queued;
            if (queued >= MaxQueue) { dropped++; continue; }
            if (queued == 0 && pending.Count == 0 && blocks > 1) starved++;
            pending.Enqueue((byte[]) data.Clone());
            if (queued == 0 && pending.Count < Prime) continue;
            while (pending.Count > 0)
            {
                int i = Free();
                if (i < 0) break;
                Marshal.Copy(pending.Dequeue(), 0, Marshal.ReadIntPtr(headers[i], 0), Chunk);
                Marshal.WriteInt32(headers[i], FlagsOffset, Marshal.ReadInt32(headers[i], FlagsOffset) & ~Done);
                used[i] = true;
                waveOutWrite(wave, headers[i], HeaderSize);
            }
            if (debug && clock.ElapsedMilliseconds >= 1000)
            {
                Console.Error.WriteLine("blocos {0} fila media {1:0.0} descartados {2} esvaziou {3}",
                                        blocks, (double) queuedSum / blocks, dropped, starved);
                blocks = queuedSum = dropped = starved = 0;
                clock.Restart();
            }
        }
        waveOutReset(wave);
        waveOutClose(wave);
    }
}
