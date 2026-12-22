using System.IO;
using System.Globalization;
using System.Text.Json;
using System.Text;
using System.Security.Cryptography;
namespace Dusk;

static class Data
{
    public static string Root = AppPaths.Calendar;
    public static string Cache = AppPaths.Cache;
    static string Local => Path.Combine(Root, "local04.json");
    public static string Flag => Path.Combine(Cache, "cloud.enabled");
    public static string Mark(DateTime d) => Path.Combine(Cache, d.ToString("yyyyMM") + ".duskdots");
    public static void Atomic(string name, string text)
    {
        string tmp = name + Guid.NewGuid().ToString("N");
        File.WriteAllText(tmp, text, new UTF8Encoding(false));
        File.Move(tmp, name, true);
    }
    public static List<Entry> Load()
    {
        if (File.Exists(Local))
            return JsonSerializer.Deserialize<List<Entry>>(File.ReadAllText(Local));
        List<Entry> list = [];
        foreach (var file in Directory.GetFiles(Root, "????????.txt"))
        {
            if (!DateTime.TryParseExact(Path.GetFileNameWithoutExtension(file), "yyyyMMdd", CultureInfo.InvariantCulture, DateTimeStyles.None, out var d))
                continue;
            foreach (var line in File.ReadAllLines(file))
            {
                if (line.Length < 16)
                    continue;
                if (TimeSpan.TryParseExact(line[..5], @"hh\:mm", CultureInfo.InvariantCulture, out var a) && TimeSpan.TryParseExact(line.Substring(8, 5), @"hh\:mm", CultureInfo.InvariantCulture, out var b))
                    list.Add(new(null, null, line[16..], d + a, d + b, false));
            }
        }
        return list;
    }
    // The desktop reads only the selected month's display fields.
    static void Preview(DateTime month, IEnumerable<Entry> entries, bool google)
    {
        var first = new DateTime(month.Year, month.Month, 1);
        var until = first.AddMonths(1);
        using var buffer = new MemoryStream();
        using var writer = new BinaryWriter(buffer, Encoding.Unicode, true);
        Span<byte> bytes = stackalloc byte[72 * sizeof(char)];
        int ordinal = 0;
        foreach (var e in entries)
        {
            ordinal = ordinal % 4095 + 1;
            if (e.End <= first || e.Start >= until)
                continue;
            var title = e.Caption.Replace('\0', ' ').Replace('\n', ' ').Replace('\r', ' ').Replace('\t', ' ');
            if (title.Length > 70)
                title = title[..(char.IsHighSurrogate(title[69]) ? 69 : 70)] + "…";
            bytes.Clear();
            Encoding.Unicode.GetBytes(title.AsSpan(), bytes);
            for (var d = e.Start.Date < first ? first : e.Start.Date; d < e.End && d < until; d = d.AddDays(1))
            {
                writer.Write((short)d.Day);
                writer.Write((short)(e.All ? -1 : e.Start.Date < d ? -2 : (int)e.Start.TimeOfDay.TotalMinutes));
                writer.Write((short)(e.End.Date > d ? 1440 : (int)e.End.TimeOfDay.TotalMinutes));
                // Preserve the low source bit and the 152-byte legacy layout.
                int flags = (google ? 1 : 0) | (e.Start.Date < d ? 2 : 0) | (e.End > d.AddDays(1) ? 4 : 0);
                writer.Write((short)(flags | ((flags & 6) == 0 ? 0 : ordinal << 3)));
                writer.Write(bytes);
            }
        }
        var target = Path.Combine(Cache, first.ToString("yyyyMM") + (google ? ".duskcloud" : ".duskpc"));
        var tmp = target + Guid.NewGuid().ToString("N");
        var plaintext = buffer.GetBuffer().AsSpan(0, checked((int)buffer.Length));
        var data = ProtectedData.Protect(plaintext, DataProtectionScope.CurrentUser, default(ReadOnlySpan<byte>));
        CryptographicOperations.ZeroMemory(plaintext);
        File.WriteAllBytes(tmp, data);
        File.Move(tmp, target, true);
    }
    public static void Persist(List<Entry> list)
    {
        Atomic(Local, JsonSerializer.Serialize(list));
        var marks = new Dictionary<string, char[]>();
        foreach (var e in list)
        {
            for (var d = e.Start.Date; d < e.End; d = d.AddDays(1))
            {
                var f = Path.Combine(Cache, d.ToString("yyyyMM") + ".dusklocal");
                if (!marks.TryGetValue(f, out var s))
                    marks[f] = s = new string('0', 31).ToCharArray();
                s[d.Day - 1] = '1';
            }
        }
        foreach (var m in marks)
        {
            Preview(DateTime.ParseExact(Path.GetFileNameWithoutExtension(m.Key) + "01", "yyyyMMdd", CultureInfo.InvariantCulture), list, false);
            Atomic(m.Key, new string(m.Value));
        }
        foreach (var f in Directory.GetFiles(Cache, "??????.dusklocal"))
            if (!marks.ContainsKey(f))
            {
                File.Delete(f);
                File.Delete(Path.ChangeExtension(f, ".duskpc"));
            }
    }
    public static void MarkMonth(DateTime month, List<Entry> entries)
    {
        var d = new DateTime(month.Year, month.Month, 1);
        var chars = new string('0', 31).ToCharArray();
        for (int i = 0; i < DateTime.DaysInMonth(d.Year, d.Month); i++)
            if (entries.Any(e => e.Hits(d.AddDays(i))))
                chars[i] = '1';
        Preview(d, entries, true);
        Atomic(Mark(d), new string(chars));
        Atomic(Flag, "1");
    }
    public static void Clear()
    {
        File.Delete(Flag);
        foreach (var f in Directory.GetFiles(Cache, "??????.duskcloud"))
            File.Delete(f);
        foreach (var f in Directory.GetFiles(Cache, "??????.duskdots"))
            File.Delete(f);
    }
}
