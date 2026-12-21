using System.IO;

namespace Dusk;

static class Holidays
{
    private static readonly Dictionary<int, string> Names = ReadNames();

    private static Dictionary<int, string> ReadNames()
    {
        var names = new Dictionary<int, string>();
        using var stream = typeof(Holidays).Assembly.GetManifestResourceStream("Dusk.Korea");
        using var reader = new StreamReader(stream);
        while (reader.ReadLine() is string line)
        {
            if (!line.StartsWith("HOLIDAY(")) continue;
            names.Add(int.Parse(line.AsSpan(8, 8)), line.Split('"')[3]);
        }
        return names;
    }

    public static string Name(DateTime day) => Names.GetValueOrDefault(day.Year * 10000 + day.Month * 100 + day.Day);
}
