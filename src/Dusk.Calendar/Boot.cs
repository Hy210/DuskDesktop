using System.IO;
using System.Globalization;
namespace Dusk;

class Boot
{
    [STAThread]
    public static int Main(string[] args)
    {
        CultureInfo.CurrentCulture = CultureInfo.InvariantCulture;
#if DUSK_TESTS
        if (args.Contains("--test"))
            return Tests.Run();
#endif
        AppPaths.Ensure();
        if (!DateTime.TryParseExact(args.FirstOrDefault(), "yyyyMMdd", CultureInfo.InvariantCulture, DateTimeStyles.None, out var d))
            d = DateTime.Today;
        int.TryParse(args.ElementAtOrDefault(1), out int theme);
        if (args.Contains("--sync"))
        {
            if (!Vault.Linked || !File.Exists(Data.Flag))
                return 1;
            try
            {
                var cloud = new Cloud();
                cloud.Connect(false, default).GetAwaiter().GetResult();
                var rows = cloud.Month(d).GetAwaiter().GetResult();
                if (File.Exists(Data.Flag) && Vault.Linked)
                    Data.MarkMonth(d, rows);
                return 0;
            }
            catch { return 2; }
        }
        using var mutex = new Mutex(true, @"Local\Dusk.Calendar04", out bool ok);
        if (!ok)
            return 1;
        System.Windows.Media.RenderOptions.ProcessRenderMode = System.Windows.Interop.RenderMode.SoftwareOnly;
        var app = new System.Windows.Application();
        try
        {
            return app.Run(new Desk(d, Math.Clamp(theme, 0, 4), SchedulePlan.Parse(args.ElementAtOrDefault(2))));
        }
        catch { System.Windows.MessageBox.Show("일정 파일 또는 편집기를 열 수 없습니다. 파일과 폴더 권한을 확인하세요."); return 1; }
    }
}
