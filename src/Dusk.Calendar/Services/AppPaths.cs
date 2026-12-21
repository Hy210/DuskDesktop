using System.IO;
namespace Dusk;

static class AppPaths
{
    static readonly string Root = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Dusk");
    public static string Auth => Path.Combine(Root, "Auth");
    public static string Calendar => Path.Combine(Root, "Calendar");
    public static string Cache => Path.Combine(Root, "Cache");
    public static void Ensure()
    {
        Directory.CreateDirectory(Calendar);
        Directory.CreateDirectory(Cache);
    }
}
