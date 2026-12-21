using System.Windows;
using System.Windows.Interop;
using System.Windows.Controls;
using System.Windows.Media;
using System.Runtime.InteropServices;
using System.Globalization;
namespace Dusk;

public partial class Desk
{
    DateTime[] chosen = [];
    ScheduleMode mode;
    readonly HashSet<DateTime> submitted = [];
    [StructLayout(LayoutKind.Sequential)]
    struct Payload
    {
        public IntPtr Key; public int Size; public IntPtr Text;
    }
    IntPtr Incoming(IntPtr hwnd, int msg, IntPtr w, IntPtr l, ref bool handled)
    {
        if (msg != 0x4A || l == IntPtr.Zero || busy || dirty)
            return IntPtr.Zero;
        var input = Marshal.PtrToStructure<Payload>(l);
        if (input.Key.ToInt64() != 0x4455534B || input.Size < 4 || input.Size > 60000 || input.Size % 2 != 0)
            return IntPtr.Zero;
        try
        {
            var days = SchedulePlan.Parse(Marshal.PtrToStringUni(input.Text, input.Size / 2 - 1));
            if (days.Length < 1)
                return IntPtr.Zero;
            Dispatcher.InvokeAsync(async () => { if (dirty || busy) return; date = days[0]; online.Clear(); loaded = false; Rebuild(); await Refresh(); BeginRange(days); });
            handled = true;
            return new IntPtr(1);
        }
        catch (FormatException) { return IntPtr.Zero; }
    }
    void BeginRange(DateTime[] dates)
    {
        if (dates.Length < 2)
            return;
        Select(null);
        loading = true;
        chosen = dates;
        var sparse = SchedulePlan.Sparse(chosen);
        mode = sparse ? ScheduleMode.Individual : ScheduleMode.Span;
        D1.Text = dates[0].ToString("yyyy-MM-dd");
        D2.Text = dates[^1].ToString("yyyy-MM-dd");
        all = !sparse;
        ShowTime();
        D1.IsReadOnly = D2.IsReadOnly = sparse;
        loading = false;
        UpdatePlan();
        Subject.Focus();
    }
    Button[] Modes => [SpanButton, DailyButton, WeekButton, EachButton];
    void SetMode(object sender, RoutedEventArgs args)
    {
        mode = (ScheduleMode)Array.IndexOf(Modes, sender);
        if (mode != ScheduleMode.Span && all && T1.Text == T2.Text)
        {
            T1.Text = "09:00";
            T2.Text = "10:00";
        }
        if (mode != ScheduleMode.Span && all)
        {
            all = false;
            ShowTime();
        }
        dirty = true;
        UpdatePlan();
    }
    void UpdatePlan()
    {
        if (loading)
            return;
        ModePanel.Visibility = current == null ? Visibility.Visible : Visibility.Collapsed;
        if (current != null)
            return;
        var buttons = Modes;
        var sparse = SchedulePlan.Sparse(chosen);
        for (int i = 0; i < buttons.Length; i++)
        {
            buttons[i].IsEnabled = !sparse || i == 3;
            buttons[i].Background = (Brush)Resources[(int)mode == i ? "Accent" : "Tile"];
            buttons[i].Foreground = (int)mode == i ? Brushes.MidnightBlue : Brushes.White;
        }
        if (sparse)
            PlanText.Text = $"{chosen.Length}일  ·  " + string.Join(", ", chosen.Select(d => d.ToString("M/d")));
        else if (DateTime.TryParseExact(D1.Text, "yyyy-MM-dd", CultureInfo.InvariantCulture, DateTimeStyles.None, out var a) && DateTime.TryParseExact(D2.Text, "yyyy-MM-dd", CultureInfo.InvariantCulture, DateTimeStyles.None, out var b) && b >= a && (b - a).Days <= 3660)
        {
            int n = (b - a).Days + 1;
            int weekdays = Enumerable.Range(0, n).Count(i => a.AddDays(i).DayOfWeek is not (DayOfWeek.Saturday or DayOfWeek.Sunday));
            PlanText.Text = mode switch
            {
                ScheduleMode.Span => $"{n}일간  ·  하나의 일정으로 저장",
                ScheduleMode.Daily => $"매일 같은 시간  ·  총 {n}회",
                ScheduleMode.Weekdays => $"월요일부터 금요일까지  ·  총 {weekdays}회",
                _ => $"날짜마다 별도 일정  ·  총 {n}건"
            };
        }
        else
            PlanText.Text = "시작일과 종료일을 확인하세요.";
        PlanText.ToolTip = PlanText.Text;
    }
    async Task<string> SaveGoogle(SchedulePlan plan, Entry old, bool delete)
    {
        if (plan.Rule != null || plan.Items.Count == 1)
        {
            await cloud.Save(plan.Items[0], delete, newId, old, plan.Rule);
            return plan.Items[0].Id ?? newId;
        }
        foreach (var entry in plan.Items)
        {
            if (submitted.Contains(entry.Start.Date))
                continue;
            Info($"Google 일정 저장 중  ·  {submitted.Count + 1} / {plan.Items.Count}");
            try
            {
                await cloud.Save(entry, false, newId + entry.Start.ToString("yyyyMMdd"));
                submitted.Add(entry.Start.Date);
            }
            catch (Exception ex)
            {
                if (submitted.Count > 0)
                {
                    foreach (var b in new[] { Subject, D1, D2, T1, T2, Place, Memo })
                        b.IsReadOnly = true;
                    All.IsEnabled = ModePanel.IsEnabled = false;
                }
                throw new UserError($"{submitted.Count}건 저장 확인. 나머지는 새로고침 후 확인하세요. " + (ex is UserError ? ex.Message : "연결을 확인하세요."));
            }
        }
        return newId + plan.Items[0].Start.ToString("yyyyMMdd");
    }
}
