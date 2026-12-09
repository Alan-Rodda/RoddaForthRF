using System;
using System.Collections.Concurrent;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Security.Cryptography;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading.Tasks;

internal sealed class ExportDocument
{
    public string Text { get; set; }
    public bool Complete { get; set; }
    public string Reason { get; set; }
}

// One receive-thread instance; ignores echoed commands and waits for the device marker.
internal sealed class ExportCapture
{
    private readonly StringBuilder line = new StringBuilder();
    private readonly StringBuilder capture = new StringBuilder();
    private readonly int timeoutMs;
    private readonly Func<DateTime> now;
    private bool active;
    private bool discardLine;
    private DateTime lastByte;
    public event Action<ExportDocument> DocumentReady;
    public ExportCapture(int timeoutMs = 60000, Func<DateTime> clock = null)
    {
        if (timeoutMs <= 0) throw new ArgumentOutOfRangeException(nameof(timeoutMs));
        this.timeoutMs = timeoutMs;
        now = clock ?? (() => DateTime.UtcNow);
    }
    public void FeedByte(byte value)
    {
        if (active) lastByte = now();
        if (value == 13) return;
        if (value == 10)
        {
            string completeLine = line.ToString();
            line.Clear();
            if (!discardLine) ProcessLine(completeLine);
            discardLine = false;
            return;
        }
        if (discardLine) return;
        if (value == 8 || value == 127)
        {
            if (line.Length > 0) line.Length--;
            return;
        }
        if (value < 32 || value > 126)
        {
            if (active) Abort("Non-ASCII data inside export.");
            line.Clear(); discardLine = true; return;
        }
        if (line.Length >= 2048)
        {
            Abort("Export line is too long."); line.Clear(); discardLine = true; return;
        }
        line.Append((char)value);
    }
    private void ProcessLine(string text)
    {
        string marker = text.Trim();
        if (marker == "EXPORT-V2")
        {
            if (active) Finish(false, "A new export began before the previous one ended.");
            capture.Clear(); capture.Append("EXPORT-V2\r\n");
            active = true; lastByte = now(); return;
        }
        if (!active) return;
        capture.Append(text).Append("\r\n");
        if (capture.Length > 1024 * 1024) { Finish(false, "Export exceeded 1 MiB."); return; }
        if (marker == "END-EXPORT") { Finish(true, null); return; }
        if (marker == "ERROR-EXPORT") { Finish(false, "Device reported ERROR-EXPORT."); return; }
        if (marker.StartsWith("Forth RF", StringComparison.Ordinal))
            Finish(false, "Device reset during export.");
    }
    public void Tick()
    {
        if (active && (now() - lastByte).TotalMilliseconds >= timeoutMs)
            Abort("Timed out waiting for END-EXPORT.");
    }
    public void Abort(string reason)
    {
        if (!active) return;
        if (line.Length > 0) capture.Append(line.ToString());
        line.Clear(); Finish(false, reason);
    }
    private void Finish(bool complete, string reason)
    {
        var document = new ExportDocument { Text = capture.ToString(), Complete = complete, Reason = reason };
        active = false; capture.Clear();
        DocumentReady?.Invoke(document);
    }
}

// A single background writer keeps disk/conversion work out of the serial receive loop.
internal sealed class TerminalExportService
{
    private readonly BlockingCollection<ExportDocument> pending = new BlockingCollection<ExportDocument>();
    private readonly Task worker;
    private readonly string firmwareDirectory;
    private readonly string captureDirectory;
    private readonly Action<string> log;
    public ExportCapture Capture { get; private set; }
    public TerminalExportService(string firmwareDirectory, string captureDirectory, int timeoutMs, Action<string> log)
    {
        this.firmwareDirectory = Path.GetFullPath(firmwareDirectory);
        this.captureDirectory = Path.GetFullPath(captureDirectory);
        this.log = log ?? (_ => { });
        Capture = new ExportCapture(timeoutMs);
        Capture.DocumentReady += d => pending.Add(d);
        worker = Task.Run(ProcessQueue);
    }
    private void ProcessQueue()
    {
        foreach (var document in pending.GetConsumingEnumerable())
        {
            string rawPath = null;
            try
            {
                Directory.CreateDirectory(captureDirectory);
                string stem = "Export-" + DateTime.UtcNow.ToString("yyyyMMdd-HHmmss-fff", CultureInfo.InvariantCulture)
                    + "-" + Guid.NewGuid().ToString("N").Substring(0, 8);
                rawPath = Path.Combine(captureDirectory, stem + (document.Complete ? ".txt" : ".partial.txt"));
                File.WriteAllText(rawPath, document.Text, new UTF8Encoding(false));
                if (!document.Complete)
                {
                    log("Export incomplete: " + document.Reason + " Partial capture: " + rawPath);
                    continue;
                }
                string outputPath = Path.Combine(firmwareDirectory, "08_generated_dictionary.inc");
                int changed, total;
                string result = FlashExportConverter.Convert(document.Text, firmwareDirectory, outputPath, out changed, out total);
                WriteAtomically(outputPath, result);
                log("Export saved: " + rawPath + Environment.NewLine + "Flash include updated: " + outputPath
                    + " (" + changed + " captured, " + total + " total definitions). Rebuild and flash when ready.");
            }
            catch (Exception ex)
            {
                log("Export conversion failed: " + ex.Message + (rawPath == null ? "" : " Capture retained: " + rawPath));
            }
        }
    }
    private static void WriteAtomically(string path, string text)
    {
        string temp = path + "." + Guid.NewGuid().ToString("N") + ".tmp";
        try
        {
            File.WriteAllText(temp, text, new UTF8Encoding(false));
            if (File.Exists(path)) File.Replace(temp, path, null);
            else File.Move(temp, path);
        }
        finally { if (File.Exists(temp)) File.Delete(temp); }
    }
    public async Task CompleteAsync()
    {
        pending.CompleteAdding();
        await worker.ConfigureAwait(false);
        pending.Dispose();
    }
}

internal static class FlashExportConverter
{
    private sealed class Row
    {
        public int Offset;
        public string Name;
        public int[] Values;
    }
    private sealed class Word
    {
        public string Name;
        public bool Constant;
        public int Value;
        public List<Row> Rows = new List<Row>();
    }
    private sealed class ExistingWord
    {
        public string Name;
        public string Label;
        public string Text;
    }
    private static readonly HashSet<string> Branches = new HashSet<string>(StringComparer.Ordinal)
        { "BRANCH", "0BRANCH", "(LOOP)", "(+LOOP)", "(?DO)" };
    private static int Number(string text, int low, int high)
    {
        int n;
        if (!Regex.IsMatch(text, @"^-?\d+$") || !int.TryParse(text, NumberStyles.AllowLeadingSign,
            CultureInfo.InvariantCulture, out n) || n < low || n > high)
            throw new InvalidDataException("Invalid decimal value '" + text + "' (expected " + low + ".." + high + ").");
        return n;
    }
    private static List<Word> Parse(string text)
    {
        var lines = text.Replace("\r\n", "\n").Replace('\r', '\n').Split('\n');
        var starts = Enumerable.Range(0, lines.Length).Where(i => lines[i].Trim() == "EXPORT-V2").ToArray();
        var ends = Enumerable.Range(0, lines.Length).Where(i => lines[i].Trim() == "END-EXPORT").ToArray();
        if (starts.Length != 1 || ends.Length != 1 || ends[0] <= starts[0])
            throw new InvalidDataException("Expected one complete EXPORT-V2 / END-EXPORT capture.");
        var words = new List<Word>(); var seen = new HashSet<string>(StringComparer.Ordinal);
        Word word = null; int expected = 0;
        for (int i = starts[0] + 1; i < ends[0]; i++)
        {
            string line = lines[i].Trim();
            if (line.Length == 0) continue;
            try
            {
                if (line == "ERROR-EXPORT") throw new InvalidDataException("Device reported ERROR-EXPORT.");
                if (line.StartsWith("MakeDef ", StringComparison.Ordinal))
                {
                    var header = Regex.Match(line, "^MakeDef \"([^\"]+)\"$");
                    if (!header.Success) throw new InvalidDataException("Malformed MakeDef header.");
                    string name = header.Groups[1].Value.ToUpperInvariant();
                    if (name.Length < 1 || name.Length > 15 || name.Any(c => c < 33 || c > 126 || c == ';' || c == '\\'))
                        throw new InvalidDataException("Invalid dictionary name.");
                    if (!seen.Add(name)) throw new InvalidDataException("Duplicate exported name " + name + "; rename or retain just one definition.");
                    word = new Word { Name = name }; words.Add(word); expected = 0; continue;
                }
                if (word == null) throw new InvalidDataException("Expected MakeDef before body data.");
                if (line.StartsWith("CREATED ", StringComparison.Ordinal) || line.StartsWith("BYTE ", StringComparison.Ordinal))
                    throw new InvalidDataException(word.Name + ": CREATE/VARIABLE storage needs SRAM allocation and reset initialisation; it cannot be placed in a Flash colon thread.");
                if (line.StartsWith("CONSTANT ", StringComparison.Ordinal))
                {
                    if (word.Constant || word.Rows.Count > 0) throw new InvalidDataException("CONSTANT must be the only body record.");
                    word.Constant = true; word.Value = Number(line.Substring(9), 0, 65535); continue;
                }
                if (word.Constant) throw new InvalidDataException("Unexpected record after CONSTANT.");
                string[] parts = Regex.Split(line, @"\s+");
                if (parts.Length < 2) throw new InvalidDataException("Expected offset and word name.");
                int offset = Number(parts[0], 0, 65535); string nameToken = parts[1].ToUpperInvariant();
                if (offset != expected) throw new InvalidDataException(word.Name + ": expected byte offset " + expected + ", got " + offset + ".");
                string[] args = parts.Skip(2).ToArray(); int[] values; int size;
                if (nameToken == "LIT" || Branches.Contains(nameToken))
                {
                    if (args.Length != 1) throw new InvalidDataException(nameToken + " requires one operand.");
                    values = new[] { nameToken == "LIT" ? Number(args[0], 0, 65535) : Number(args[0], -32768, 32767) }; size = 4;
                }
                else if (nameToken == ".\"" || nameToken == "S\"")
                {
                    if (args.Length == 0) throw new InvalidDataException("String count is missing.");
                    int count = Number(args[0], 0, 120);
                    if (args.Length != count + 1) throw new InvalidDataException("String count does not match its bytes.");
                    values = new[] { count }.Concat(args.Skip(1).Select(a => Number(a, 0, 255))).ToArray();
                    size = 4 + (count + 1) / 2 * 2;
                    if (nameToken == "S\"") throw new InvalidDataException("S\" currently returns an SRAM address; Flash string-address support is not implemented.");
                }
                else
                {
                    if (args.Length != 0) throw new InvalidDataException("Unexpected operand after " + nameToken + ".");
                    if (Regex.IsMatch(nameToken, @"^-?\d+$")) throw new InvalidDataException("Unresolved numeric XT: " + nameToken + ".");
                    values = Array.Empty<int>(); size = 2;
                }
                word.Rows.Add(new Row { Offset = offset, Name = nameToken, Values = values }); expected += size;
            }
            catch (InvalidDataException ex) { throw new InvalidDataException("Line " + (i + 1) + ": " + ex.Message, ex); }
        }
        foreach (var w in words)
        {
            if (w.Constant) continue;
            if (w.Rows.Count == 0 || w.Rows[w.Rows.Count - 1].Name != "EXIT") throw new InvalidDataException(w.Name + ": body must end in EXIT.");
            var offsets = new HashSet<int>(w.Rows.Select(r => r.Offset));
            foreach (var r in w.Rows.Where(r => Branches.Contains(r.Name)))
                if (!offsets.Contains(r.Offset + 2 + r.Values[0]))
                    throw new InvalidDataException(w.Name + ": branch at " + r.Offset + " does not target an instruction boundary.");
        }
        return words;
    }
    private static string LabelFor(string name)
    {
        string slug = Regex.Replace(name, "[^A-Z0-9_]", "_");
        if (slug.Length > 20) slug = slug.Substring(0, 20);
        using (var sha = SHA256.Create())
        {
            string hash = BitConverter.ToString(sha.ComputeHash(Encoding.ASCII.GetBytes(name))).Replace("-", "").Substring(0, 10);
            return "XT_GEN_" + slug + "_" + hash;
        }
    }
    private static List<ExistingWord> ReadExisting(string path)
    {
        var words = new List<ExistingWord>();
        if (!File.Exists(path)) return words;
        string text = File.ReadAllText(path);
        if (string.IsNullOrWhiteSpace(text)) return words;
        if (!text.StartsWith("; Generated from EXPORT-V2", StringComparison.Ordinal))
            throw new InvalidDataException("The existing generated include has no recognised generated-file header. Preserve it and choose a generated module before exporting.");
        var matches = Regex.Matches(text, "^MakeDef \"([^\"]+)\"\\r?$", RegexOptions.Multiline);
        var seen = new HashSet<string>(StringComparer.Ordinal);
        for (int i = 0; i < matches.Count; i++)
        {
            string block = text.Substring(matches[i].Index, (i + 1 < matches.Count ? matches[i + 1].Index : text.Length) - matches[i].Index).TrimEnd();
            string name = matches[i].Groups[1].Value.ToUpperInvariant();
            var label = Regex.Match(block, "^MakeDef [^\\n]+\\r?\\n([A-Za-z_][A-Za-z_0-9]*):\\s*\\r?\\n[ \\t]*jmp DOCOL\\b");
            if (!seen.Add(name) || !label.Success) throw new InvalidDataException("Cannot safely preserve existing generated definition " + name + ".");
            words.Add(new ExistingWord { Name = name, Label = label.Groups[1].Value, Text = block });
        }
        if (matches.Count == 0 && text.Split('\n').Any(l => l.Trim().Length > 0 && !l.TrimStart().StartsWith(";", StringComparison.Ordinal)))
            throw new InvalidDataException("Existing generated file contains unrecognised content; it was not replaced.");
        if (words.Select(w => w.Label).Distinct(StringComparer.Ordinal).Count() != words.Count)
            throw new InvalidDataException("Duplicate assembler labels in the existing generated file.");
        return words;
    }
    private static string Emit(Word word, string prefix, Dictionary<string, string> lookup, bool native)
    {
        string tokenDirective = native ? "    FlashToken " : "    .dw ";
        var result = new StringBuilder();
        result.Append("MakeDef \"").Append(word.Name).Append("\"\r\n").Append(prefix).Append(":\r\n    jmp DOCOL\r\n");
        if (word.Constant)
        {
            result.Append(tokenDirective).Append(lookup["LIT"]).Append("\r\n    .dw ").Append(word.Value)
                .Append("\r\n").Append(tokenDirective).Append(lookup["EXIT"]).Append("\r\n");
            return result.ToString();
        }
        var targets = new HashSet<int>(word.Rows.Where(r => Branches.Contains(r.Name)).Select(r => r.Offset + 2 + r.Values[0]));
        foreach (var row in word.Rows)
        {
            if (targets.Contains(row.Offset)) result.Append(prefix).Append("_B").Append(row.Offset).Append(":\r\n");
            string xt;
            if (!lookup.TryGetValue(row.Name, out xt)) throw new InvalidDataException(word.Name + ": unknown dependency " + row.Name + "; export it too or install it in Flash first.");
            result.Append(tokenDirective).Append(xt).Append("\r\n");
            if (row.Name == "LIT") result.Append("    .dw ").Append(row.Values[0]).Append("\r\n");
            else if (Branches.Contains(row.Name)) result.Append("    .dw ").Append(prefix).Append("_B").Append(row.Offset + 2 + row.Values[0]).Append("*2\r\n");
            else if (row.Name == ".\"")
            {
                int count = row.Values[0]; result.Append("    .dw ").Append(count).Append("\r\n");
                if (count > 0)
                {
                    var data = row.Values.Skip(1).ToList(); if ((count & 1) != 0) data.Add(0);
                    result.Append("    .db ").Append(string.Join(", ", data)).Append("\r\n");
                }
            }
        }
        return result.ToString();
    }
    private static string UpgradeBlock(string block, bool native)
    {
        if (!native)
        {
            if (Regex.IsMatch(block, @"^[ \t]*FlashToken\s+", RegexOptions.Multiline))
                throw new InvalidDataException("This generated dictionary requires the Flash-continuation firmware; do not use it with an older build.");
            return block;
        }
        // Generated bare-symbol cells are execution tokens. Numeric, packed-string,
        // and label*2 branch operand data are deliberately left unchanged.
        return Regex.Replace(block, @"^([ \t]*)\.dw[ \t]+([A-Za-z_][A-Za-z_0-9]*)[ \t]*\r?$",
            "$1FlashToken $2", RegexOptions.Multiline);
    }
    public static string Convert(string capture, string firmwareDirectory, string outputPath, out int changed, out int total)
    {
        var words = Parse(capture);
        var scanner = new SourceScanner(firmwareDirectory, outputPath); scanner.Load();
        var existing = ReadExisting(outputPath);
        var oldByName = existing.ToDictionary(w => w.Name, StringComparer.Ordinal);
        var lookup = new Dictionary<string, string>(scanner.Names, StringComparer.Ordinal);
        foreach (var old in existing)
        {
            if (lookup.ContainsKey(old.Name) && old.Name != "AUTOSTARTS") throw new InvalidDataException(old.Name + " conflicts with the base Flash dictionary.");
            lookup[old.Name] = old.Label;
        }
        foreach (var w in words)
        {
            if (scanner.Names.ContainsKey(w.Name) && w.Name != "AUTOSTARTS") throw new InvalidDataException(w.Name + " already exists in the base Flash dictionary; rename the RAM word.");
            string label = oldByName.ContainsKey(w.Name) ? oldByName[w.Name].Label : LabelFor(w.Name);
            if (scanner.Labels.Contains(label)) throw new InvalidDataException("Assembler label collision for " + w.Name + ".");
            lookup[w.Name] = label;
        }
        if (!lookup.ContainsKey("LIT") || !lookup.ContainsKey("EXIT")) throw new InvalidDataException("Source dictionary is missing LIT or EXIT.");
        var generated = words.ToDictionary(w => w.Name, w => Emit(w, lookup[w.Name], lookup, scanner.NativeContinuations), StringComparer.Ordinal);
        var output = new StringBuilder("; Generated from EXPORT-V2 by Rodda Forth Terminal. Do not edit by hand.\r\n; Included before FLASH_LAST_HEADER; branch destinations use label*2.\r\n\r\n");
        if (scanner.NativeContinuations) output.Append(".set GENERATED_FLASH_CONTINUATIONS = 1\r\n\r\n");
        var emitted = new HashSet<string>(StringComparer.Ordinal);
        foreach (var old in existing)
        {
            output.Append(generated.ContainsKey(old.Name) ? generated[old.Name].TrimEnd() : UpgradeBlock(old.Text, scanner.NativeContinuations)).Append("\r\n\r\n"); emitted.Add(old.Name);
        }
        foreach (var w in words)
            if (emitted.Add(w.Name)) output.Append(generated[w.Name].TrimEnd()).Append("\r\n\r\n");
        changed = words.Count; total = emitted.Count;
        return output.ToString();
    }

    private sealed class SourceScanner
    {
        public readonly Dictionary<string, string> Names = new Dictionary<string, string>(StringComparer.Ordinal);
        public readonly HashSet<string> Labels = new HashSet<string>(StringComparer.Ordinal);
        private readonly Dictionary<string, int> symbols = new Dictionary<string, int>(StringComparer.Ordinal);
        private readonly HashSet<string> includeStack = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        private readonly string folder, output;
        private string pendingName;
        public bool NativeContinuations
        {
            get { int n; return symbols.TryGetValue("FLASH_CONTINUATIONS", out n) && n == 1; }
        }
        public SourceScanner(string folder, string output) { this.folder = Path.GetFullPath(folder); this.output = Path.GetFullPath(output); }
        private int Atom(string text)
        {
            text = text.Trim(); int n;
            // The output include is skipped during the base-name scan. Its format
            // is validated/upgraded by ReadExisting/UpgradeBlock and Emit instead.
            if (text == "GENERATED_FLASH_CONTINUATIONS") return 1;
            if (symbols.TryGetValue(text, out n)) return n;
            if (text.StartsWith("0x", StringComparison.OrdinalIgnoreCase) && int.TryParse(text.Substring(2), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out n)) return n;
            if (int.TryParse(text, NumberStyles.Integer, CultureInfo.InvariantCulture, out n)) return n;
            throw new InvalidDataException("Unsupported source expression: " + text);
        }
        private int Expression(string text)
        {
            var compare = Regex.Match(text, @"^(.+?)\s*(==|!=)\s*(.+)$");
            if (compare.Success)
            {
                bool equal = Expression(compare.Groups[1].Value) == Expression(compare.Groups[3].Value);
                return (compare.Groups[2].Value == "==" ? equal : !equal) ? 1 : 0;
            }
            var arithmetic = Regex.Match(text, @"^([A-Za-z_][A-Za-z_0-9]*|0x[0-9A-Fa-f]+|\d+)\s*([+-])\s*([A-Za-z_][A-Za-z_0-9]*|0x[0-9A-Fa-f]+|\d+)$");
            if (arithmetic.Success) return arithmetic.Groups[2].Value == "+" ? Atom(arithmetic.Groups[1].Value) + Atom(arithmetic.Groups[3].Value) : Atom(arithmetic.Groups[1].Value) - Atom(arithmetic.Groups[3].Value);
            return Atom(text);
        }
        public void Load()
        {
            Walk(Path.Combine(folder, "main.asm"));
            if (Labels.Contains("XT_DOT_QUOTE")) Names[".\""] = "XT_DOT_QUOTE";
            if (Labels.Contains("XT_S_QUOTE")) Names["S\""] = "XT_S_QUOTE";
        }
        private void Walk(string path)
        {
            path = Path.GetFullPath(path);
            if (string.Equals(path, output, StringComparison.OrdinalIgnoreCase) ||
                string.Equals(path, Path.Combine(folder, "08_generated_dictionary.inc"), StringComparison.OrdinalIgnoreCase)) return;
            if (!includeStack.Add(path)) throw new InvalidDataException("Source include cycle: " + path);
            if (!File.Exists(path)) throw new FileNotFoundException("Missing source include", path);
            bool macro = false, active = true;
            var conditions = new Stack<Tuple<bool, bool>>();
            foreach (string raw in File.ReadAllLines(path))
            {
                string line = raw.Split(';')[0].Trim();
                if (line.StartsWith(".macro ", StringComparison.OrdinalIgnoreCase)) { macro = true; continue; }
                if (line.Equals(".endmacro", StringComparison.OrdinalIgnoreCase)) { macro = false; continue; }
                if (macro) continue;
                if (line.StartsWith(".if ", StringComparison.Ordinal))
                {
                    bool truth = active && Expression(line.Substring(4)) != 0;
                    conditions.Push(Tuple.Create(active, truth)); active = active && truth; continue;
                }
                if (line == ".else")
                {
                    if (conditions.Count == 0) throw new InvalidDataException("Unbalanced .else in " + path);
                    var c = conditions.Peek(); active = c.Item1 && !c.Item2; continue;
                }
                if (line == ".endif")
                {
                    if (conditions.Count == 0) throw new InvalidDataException("Unbalanced .endif in " + path);
                    active = conditions.Pop().Item1; continue;
                }
                if (!active) continue;
                var equ = Regex.Match(line, @"^\.equ\s+(\w+)\s*=\s*(.+)$");
                if (equ.Success)
                {
                    try { symbols[equ.Groups[1].Value] = Expression(equ.Groups[2].Value); }
                    catch (InvalidDataException) { } // Unused high()/register equates are not needed for name lookup.
                    continue;
                }
                var include = Regex.Match(line, "^\\.include\\s+\"([^\"]+)\"$");
                if (include.Success)
                {
                    string name = include.Groups[1].Value;
                    if (!name.Equals("m4809def.inc", StringComparison.OrdinalIgnoreCase) && !name.Equals("m328pdef.inc", StringComparison.OrdinalIgnoreCase))
                      Walk(Path.Combine(Path.GetDirectoryName(path), name));
                    continue;
      
                }
                var definition = Regex.Match(line, "^(MakeDef|RuntimeName)\\s+\"([^\"]+)\"$");
                if (definition.Success) { pendingName = definition.Groups[2].Value.ToUpperInvariant(); continue; }
                var label = Regex.Match(line, @"^([A-Za-z_][A-Za-z_0-9]*):");
                if (label.Success)
                {
                    string name = label.Groups[1].Value; Labels.Add(name);
                    if (pendingName != null) { Names[pendingName] = name; pendingName = null; }
                }
            }
            if (conditions.Count != 0) throw new InvalidDataException("Unbalanced source conditionals: " + path);
            includeStack.Remove(path);
        }
    }
}
