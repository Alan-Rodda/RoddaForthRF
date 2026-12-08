using System;
using System.Collections.Concurrent;
using System.IO.Ports;
using System.IO;
using System.Text.Json;
using System.Linq;
using System.Runtime.InteropServices;
using System.Threading;
using System.Threading.Tasks;

internal static class Program
{
    private static TerminalExportService exportService;
    private static int EchoTimeoutMs = 2500;
    private static int LineTimeoutMs = 10000;
    private static int ExportTimeoutMs = 60000;
    private static int BaudRate = 115200;
    private const int BatchSize = 16; // Protocol constant, not a user preference.
    private static volatile bool running = true;
    private static readonly BlockingCollection<byte> echoes = new BlockingCollection<byte>();
    private static volatile bool pasteActive = false;
    // Only capture character echoes while an actual paste batch is outstanding.
    // Forth prompts and results must never enter the echo FIFO.
    private static volatile bool captureEcho = false;
    private static readonly object outputLock = new object();
    private static readonly System.Text.StringBuilder outputLine = new System.Text.StringBuilder();
    private static readonly AutoResetEvent lineFinished = new AutoResetEvent(false);
    // Step 1: an input-line mirror, updated ONLY by bytes echoed by the Nano.
    // Manual input is correlated with a FIFO of transmitted characters;
    // paste input uses the existing captureEcho window.
    private static readonly object inputLock = new object();
    private static readonly System.Text.StringBuilder confirmedInput = new System.Text.StringBuilder();
    private static int displayedInputLength = 0; // Characters shown for the current manual input line.
    private static readonly System.Collections.Generic.Queue<byte> pendingManualEchoes =
        new System.Collections.Generic.Queue<byte>();

    private static void ApplyConfirmedEcho(byte value)
    {
        lock (inputLock)
        {
            if (value == 8 || value == 127)
            {
                if (confirmedInput.Length > 0) confirmedInput.Length--;
            }
            else if (value >= 32 && value <= 126 && confirmedInput.Length < 254)
                confirmedInput.Append((char)value);
        }
    }

    private static void ResetConfirmedInput()
    {
        lock (inputLock)
        {
            confirmedInput.Clear();
            pendingManualEchoes.Clear();
            displayedInputLength = 0;
        }
    }

    // The Nano ignores a backspace at an empty TIB, non-printing controls,
    // and printable input beyond 254 bytes. Do not queue echoes for bytes
    // that the target will ignore. Include outstanding echoes when estimating
    // the target's input length, so fast typing and key-repeat stay coherent.
    private static bool SendManualByte(SerialPort port, byte value)
    {
        // Both target key codes delete, but its echoed deletion byte is 0x08.
        if (value == 127) value = 8;
        if (value != 13)
        {
            if (value != 8 && value != 127 && (value < 32 || value > 126)) return true;
            lock (inputLock)
            {
                int projectedLength = confirmedInput.Length;
                foreach (byte pending in pendingManualEchoes)
                {
                    if (pending == 8 || pending == 127)
                        projectedLength = Math.Max(0, projectedLength - 1);
                    else if (pending >= 32 && pending <= 126)
                        projectedLength = Math.Min(254, projectedLength + 1);
                }
                bool deleting = value == 8 || value == 127;
                if ((deleting && projectedLength == 0) || (!deleting && projectedLength >= 254))
                    return true;
                pendingManualEchoes.Enqueue(value);
            }
        }
        if (SendByte(port, value)) return true;
        ResetConfirmedInput();
        return false;
    }

    // Called only after a confirmed deletion (or during an active paste).
    // Handle a wrapped input line, rather than stopping at column zero.
    private static void ErasePreviousConsoleCharacter()
    {
        int left = Console.CursorLeft;
        int top = Console.CursorTop;
        if (left > 0) left--;
        else
        {
            if (top == 0) return;
            top--;
            left = Console.BufferWidth - 1;
        }
        Console.SetCursorPosition(left, top);
        Console.Write(' ');
        Console.SetCursorPosition(left, top);
    }

    private static async Task Main(string[] args)
    {
           
        Console.Clear();
        Console.WriteLine("Rodda Forth PC Terminal v0.8n");
        if (!ClipboardReader.Clear())
            Console.WriteLine("Warning: could not clear the clipboard.");
        Console.WriteLine();

        // Load configuration from the executable's directory, not the current working directory.
        // The first command-line argument, when supplied, still overrides the COM port.
        string configPath = Path.Combine(AppContext.BaseDirectory, "appsettings.json");
        TerminalSettings settings;
        try
        {
            if (!File.Exists(configPath))
                throw new FileNotFoundException("Configuration file not found", configPath);
            settings = JsonSerializer.Deserialize<TerminalSettings>(File.ReadAllText(configPath),
                new JsonSerializerOptions { PropertyNameCaseInsensitive = true })
                ?? throw new InvalidDataException("Configuration is empty.");
            if (!string.Equals(settings.Transport, "Serial", StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("This version supports Transport=Serial only.");
            if (settings.Serial == null || settings.Terminal == null)
                throw new InvalidDataException("Serial and Terminal sections are required.");
            if (settings.Serial.BaudRate <= 0 || settings.Terminal.EchoTimeoutMs <= 0 ||
                settings.Terminal.AckTimeoutMs <= 0)
                throw new InvalidDataException("BaudRate and timeouts must be positive.");
            if (!string.Equals(settings.Terminal.PasteKey, "F2", StringComparison.OrdinalIgnoreCase))
                throw new InvalidDataException("Only PasteKey=F2 is supported by this version.");
        }
        catch (Exception ex)
        {
            Console.WriteLine("Configuration error: " + ex.Message);
            return;
        }
        EchoTimeoutMs = settings.Terminal.EchoTimeoutMs;
        LineTimeoutMs = settings.Terminal.AckTimeoutMs;
        BaudRate = settings.Serial.BaudRate;
        string firmwareDirectory, captureDirectory;
        try
        {
            if (settings.Export == null) settings.Export = new ExportPreferences();
            if (settings.Export.TimeoutMs <= 0) throw new InvalidDataException("Export.TimeoutMs must be positive.");
            ExportTimeoutMs = settings.Export.TimeoutMs;
            string selected = (settings.Export.FirmwareDirectory ?? "").Trim().Trim('"');
            if (selected.Length == 0)
            {
                Console.Write("Firmware source folder (contains main.asm): ");
                selected = (Console.ReadLine() ?? "").Trim().Trim('"');
            }
            if (selected.Length == 0) throw new InvalidDataException("A firmware source folder is required for automatic export conversion.");
            firmwareDirectory = Path.GetFullPath(Path.IsPathRooted(selected) ? selected : Path.Combine(AppContext.BaseDirectory, selected));
            if (!File.Exists(Path.Combine(firmwareDirectory, "main.asm")))
                throw new InvalidDataException("The firmware folder does not contain main.asm.");
            string definitions = File.ReadAllText(Path.Combine(firmwareDirectory, "06_flash_colon_definitions.inc"));
            int includePosition = definitions.IndexOf(".include \"08_generated_dictionary.inc\"", StringComparison.Ordinal);
            int lastHeaderPosition = definitions.IndexOf("FLASH_LAST_HEADER:", StringComparison.Ordinal);
            if (includePosition < 0 || lastHeaderPosition < 0 || includePosition >= lastHeaderPosition)
                throw new InvalidDataException("Install the supplied firmware files: the generated dictionary include must precede FLASH_LAST_HEADER.");
            string captureSetting = settings.Export.CaptureDirectory ?? "Exports";
            captureDirectory = Path.GetFullPath(Path.IsPathRooted(captureSetting) ? captureSetting : Path.Combine(firmwareDirectory, captureSetting));
            settings.Export.FirmwareDirectory = firmwareDirectory;
            try { File.WriteAllText(configPath, JsonSerializer.Serialize(settings, new JsonSerializerOptions { WriteIndented = true })); }
            catch (Exception ex) { Console.WriteLine("Could not save the folder preference; using it for this session: " + ex.Message); }
        }
        catch (Exception ex) { Console.WriteLine("Export configuration error: " + ex.Message); return; }
        Console.WriteLine("Automatic EXPORT: captures and Flash conversion enabled for " + firmwareDirectory);

        string[] ports = SerialPort.GetPortNames().OrderBy(x => x).ToArray();
        Console.Write("Available ports: " + string.Join(", ", ports) + " ");
        string portName = args.Length > 0 ? args[0].Trim() : (settings.Serial.Port ?? "").Trim();
        if (portName.Length == 0)
        {
            Console.Write("Nano COM port: ");
            portName = (Console.ReadLine() ?? "").Trim();
        }
        if (portName.Length == 0) return;
        using (var port = new SerialPort(portName, BaudRate, Parity.None, 8, StopBits.One))
        {
            port.ReadTimeout = 100;
            port.WriteTimeout = 2000;
            port.Handshake = Handshake.None;
            port.DtrEnable = false;
            port.RtsEnable = false;
            try { port.Open(); }
            catch (Exception ex) { Console.WriteLine("Open failed: " + ex.Message); return; }
            Console.WriteLine("(Connected to " + portName + ") F2: paste; Ctrl+]: exit.");
            Console.WriteLine();
            exportService = new TerminalExportService(firmwareDirectory, captureDirectory, settings.Export.TimeoutMs, PrintExportStatus);
            Task receive = Task.Run(() => ReceiveLoop(port));
            try
            {
                while (running)
                {
                    ConsoleKeyInfo key = Console.ReadKey(true);
                    if ((key.Modifiers & ConsoleModifiers.Control) != 0 && key.Key == ConsoleKey.Oem6) break;
                    if (key.Key == ConsoleKey.F2)
                    {
                        string pasted = ClipboardReader.ReadText();
                        if (pasted == null) Console.WriteLine("\nClipboard unavailable.");
                        else SendPastedText(port, pasted);
                        continue;
                    }
                    byte value;
                    if (key.Key == ConsoleKey.Enter) value = 13;
                    else if (key.Key == ConsoleKey.Backspace) value = 8;
                    else if (key.KeyChar > 0 && key.KeyChar <= 255) value = (byte)key.KeyChar;
                    else continue;
                    SendManualByte(port, value);
                }
            }
            finally
            {
                running = false;
                await receive;
                exportService.Capture.Abort("Terminal closed before END-EXPORT.");
                await exportService.CompleteAsync();
            }
        }
    }

    private static void ReceiveLoop(SerialPort port)
    {
        while (running)
        {
            try
            {
                int n = port.ReadByte();
                if (n < 0) continue;
                byte value = (byte)n;
                // 0x1E is a silent line-complete notification sent by
                // Nano Every only when compile_mode remains active.
                // Consume it before display, line parsing and echo capture.
                if (value == 0x1E)
                {
                    if (pasteActive) lineFinished.Set();
                    continue;
                }
                if (pasteActive)
                {
                    lock (outputLock)
                    {
                        if (value == 10)
                        {
                            // Completed interpreted line or closing semicolon.
                            // Compiling lines instead send a silent 0x1E marker.
                            string status = outputLine.ToString().TrimEnd();
                            if (status.EndsWith(" ok", StringComparison.Ordinal))
                                lineFinished.Set();
                            outputLine.Clear();
                        }
                        else if (value != 13 && outputLine.Length < 1024) outputLine.Append((char)value);
                    }
                }
                // Step 2: manual-input display is driven by *matched* Nano echoes.
                // An unmatched backspace must never erase the prompt or prior output.
                bool matchedManual = false;
                bool eraseManual = false;
                if (!pasteActive && value != 10 && value != 13)
                {
                    lock (inputLock)
                    {
                        if (pendingManualEchoes.Count > 0 &&
                            pendingManualEchoes.Peek() == value)
                        {
                            pendingManualEchoes.Dequeue();
                            matchedManual = true;
                            if (value == 8 || value == 127)
                            {
                                // Only erase a character that was previously displayed
                                // and confirmed as part of this input line.
                                if (confirmedInput.Length > 0 && displayedInputLength > 0)
                                {
                                    confirmedInput.Length--;
                                    displayedInputLength--;
                                    eraseManual = true;
                                }
                            }
                            else if (value >= 32 && value <= 126)
                            {
                                if (confirmedInput.Length < 254)
                                {
                                    confirmedInput.Append((char)value);
                                    displayedInputLength++;
                                }
                            }
                        }
                    }
                }
                else if (pasteActive && captureEcho && value >= 32 && value <= 126)
                    ApplyConfirmedEcho(value);

                lock (outputLock)
                {
                    switch (value)
                    {
                        case 8:
                        case 127:
                            if (pasteActive || eraseManual)
                            {
                                // Do not backspace into the previous line or prompt.
                                ErasePreviousConsoleCharacter();
                            }
                            break;
                        case 13:
                            Console.Write('\r');
                            break;
                        case 10:
                            Console.Write('\n');
                            ResetConfirmedInput();
                            break;
                        default:
                            // For manual input, printable echoes are shown only if
                            // they match the next outstanding keyboard character.
                            // Unsolicited Forth output remains visible as before.
                            Console.Write((char)value);
                            if (pasteActive && captureEcho) echoes.Add(value);
                            break;
                    }
                }
                // Capture device lines independently of keyboard, echo and paste state.
                exportService.Capture.FeedByte(value);
            }
            catch (TimeoutException) { exportService.Capture.Tick(); }
            catch (Exception ex)
            {
                exportService.Capture.Abort("Serial receive stopped: " + ex.Message);
                if (running) Console.WriteLine("\nReceive error: " + ex.Message);
                running = false;
            }
        }
    }

    private static void PrintExportStatus(string message)
    {
        lock (outputLock) Console.WriteLine("\n[EXPORT] " + message);
    }

    private static bool SendByte(SerialPort port, byte value)
    {
        try { port.Write(new byte[] { value }, 0, 1); return true; }
        catch (Exception ex) { Console.WriteLine("\nSend error: " + ex.Message); running = false; return false; }
    }

    private static bool SendPastedText(SerialPort port, string pasted)
    {
        string[] lines = pasted.Replace("\r\n", "\n").Replace('\r', '\n').Split('\n');
        int count = lines.Length;
        if (count > 0 && lines[count - 1].Length == 0) count--;
        pasteActive = true;
        try
        {
            for (int i = 0; i < count && running; i++)
            {
                string line = lines[i];
                if (line.Length > 254 || line.Any(c => c > 127 || c == '\0'))
                {
                    Console.WriteLine("\nPaste stopped: invalid or overlong line " + (i + 1));
                    return false;
                }
                captureEcho = false;
                ResetConfirmedInput();
                while (echoes.TryTake(out _)) { }
                lock (outputLock) outputLine.Clear();
                lineFinished.Reset();
                for (int offset = 0; offset < line.Length && running; offset += BatchSize)
                {
                    int size = Math.Min(BatchSize, line.Length - offset);
                    byte[] frame = new byte[2 + size];
                    frame[0] = 0;
                    frame[1] = (byte)size;
                    for (int j = 0; j < size; j++) frame[2 + j] = (byte)line[offset + j];
                    // Arm the echo FIFO only for this batch. Previous-line
                    // prompts have already been consumed by lineFinished.
                    while (echoes.TryTake(out _)) { }
                    captureEcho = true;
                    try { port.Write(frame, 0, frame.Length); }
                    catch (Exception ex)
                    {
                        Console.WriteLine("\nSend error: " + ex.Message);
                        running = false;
                        return false;
                    }
                    // The first character can be preceded by delayed startup or
                    // previous-line output. Skip that output until the first echo.
                    for (int j = 0; j < size; j++)
                    {
                        byte expected = frame[2 + j];
                        byte received;
                        long deadline = Environment.TickCount64 + EchoTimeoutMs;
                        bool matched = false;
                        while (Environment.TickCount64 < deadline)
                        {
                            int remaining = (int)Math.Max(1, deadline - Environment.TickCount64);
                            if (!echoes.TryTake(out received, remaining)) break;
                            if (received == expected) { matched = true; break; }
                            if (j != 0 || offset != 0)
                            {
                                Console.WriteLine($"\nPaste mismatch: expected 0x{expected:X2}, received 0x{received:X2} at line {i + 1}, character {offset + j + 1}.");
                                return false;
                            }
                        }
                        if (!matched)
                        {
                            Console.WriteLine($"\nPaste timeout at line {i + 1}, character {offset + j + 1}.");
                            return false;
                        }
                    }
                    captureEcho = false;
                    while (echoes.TryTake(out _)) { }
                }
                if (!SendByte(port, 13)) return false;
                // Wait until Forth finishes interpreting this line before sending
                // another line. This also prevents the previous ' ok' from
                // contaminating the next line's echo verification.
                bool exporting = line.Trim().Equals("EXPORT", StringComparison.OrdinalIgnoreCase) ||
                    line.TrimStart().StartsWith("EXPORT ", StringComparison.OrdinalIgnoreCase);
                int responseTimeoutMs = exporting ? Math.Max(LineTimeoutMs, ExportTimeoutMs) : LineTimeoutMs;
                if (!lineFinished.WaitOne(responseTimeoutMs))
                {
                    Console.WriteLine($"\nPaste stopped: no Forth line response after line {i + 1}.");
                    return false;
                }
            }
            return true;
        }
        finally { captureEcho = false; pasteActive = false; while (echoes.TryTake(out _)) { } }
    }

}

internal static class ClipboardReader
{
    private const uint CF_UNICODETEXT = 13;
    [DllImport("user32.dll", SetLastError = true)] private static extern bool OpenClipboard(IntPtr hwnd);
    [DllImport("user32.dll", SetLastError = true)] private static extern bool CloseClipboard();
    [DllImport("user32.dll", SetLastError = true)] private static extern bool EmptyClipboard();
    [DllImport("user32.dll", SetLastError = true)] private static extern IntPtr GetClipboardData(uint format);
    [DllImport("kernel32.dll", SetLastError = true)] private static extern IntPtr GlobalLock(IntPtr memory);
    [DllImport("kernel32.dll", SetLastError = true)] private static extern bool GlobalUnlock(IntPtr memory);
    public static bool Clear()
    {
        for (int attempt = 0; attempt < 5; attempt++)
        {
            if (!OpenClipboard(IntPtr.Zero)) { Thread.Sleep(30); continue; }
            try
            {
                return EmptyClipboard();
            }
            finally { CloseClipboard(); }
        }
        return false;
    }

    public static string ReadText()
    {
        for (int attempt = 0; attempt < 5; attempt++)
        {
            if (!OpenClipboard(IntPtr.Zero)) { Thread.Sleep(30); continue; }
            try
            {
                IntPtr handle = GetClipboardData(CF_UNICODETEXT);
                if (handle == IntPtr.Zero) return null;
                IntPtr pointer = GlobalLock(handle);
                if (pointer == IntPtr.Zero) return null;
                try { return Marshal.PtrToStringUni(pointer); }
                finally { GlobalUnlock(handle); }
            }
            finally { CloseClipboard(); }
        }
        return null;
    }
}

// Configuration data only. HID settings are retained for the future transport implementation.
internal sealed class TerminalSettings
{
    public string Transport { get; set; } = "Serial";
    public HidSettings HID { get; set; } = new HidSettings();
    public SerialSettings Serial { get; set; } = new SerialSettings();
    public TerminalPreferences Terminal { get; set; } = new TerminalPreferences();
    public ExportPreferences Export { get; set; } = new ExportPreferences();
}
internal sealed class HidSettings
{
    public string VendorId { get; set; } = "0x16C0";
    public string ProductId { get; set; } = "0x27DA";
}
internal sealed class SerialSettings
{
    public string Port { get; set; } = "";
    public int BaudRate { get; set; } = 115200;
}
internal sealed class TerminalPreferences
{
    public int AckTimeoutMs { get; set; } = 10000;
    public int EchoTimeoutMs { get; set; } = 2500;
    public string PasteKey { get; set; } = "F2";
}

internal sealed class ExportPreferences
{
    public string FirmwareDirectory { get; set; } = "";
    public string CaptureDirectory { get; set; } = "Exports";
    public int TimeoutMs { get; set; } = 60000;
}
