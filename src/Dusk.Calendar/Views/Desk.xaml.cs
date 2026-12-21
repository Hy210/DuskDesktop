using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Threading;
using System.Globalization;
using Microsoft.Win32;
namespace Dusk;

public partial class Desk : Window
{
    DateTime date;
    readonly Cloud cloud = new();
    readonly DispatcherTimer timer = new() { Interval = TimeSpan.FromMinutes(2) };
    readonly CancellationTokenSource stop = new();
    List<Entry> local, online = [];
    Entry current;
    bool loading, dirty, busy, all, loaded;
    string newId;
    static string Hex(int i) => i.ToString("x6");
    static Color ColorOf(string s) => (Color)ColorConverter.ConvertFromString("#" + s);
    public Desk(DateTime d, int theme, DateTime[] initial = null)
    {
        InitializeComponent();
        SourceInitialized += (_, _) => ((System.Windows.Interop.HwndSource)PresentationSource.FromVisual(this)).AddHook(Incoming);
        date = d;
        string[] colors = ["82f5ec", "ffba83", "a7ffd6", "fce6a1", "e2ebff"], backs = ["101326", "1c1020", "081a21", "171816", "121722"];
        Planet.Color = ColorOf(colors[theme]);
        Resources["Accent"] = new SolidColorBrush(ColorOf(colors[theme]));
        Resources["Base"] = new SolidColorBrush(ColorOf(backs[theme]));
        var c = ColorOf(backs[theme]);
        Resources["Tile"] = new SolidColorBrush(Color.FromRgb((byte)(c.R + 18), (byte)(c.G + 21), (byte)(c.B + 26)));
        local = Data.Load();
        foreach (var b in new[] { Subject, D1, T1, D2, T2, Place, Memo })
            b.TextChanged += (_, _) => { if (!loading) { dirty = true; if (b == D1 || b == D2) UpdatePlan(); } };
        Closing += (_, e) => { if (busy && Vault.Linked) { Info("진행 중인 요청이 끝날 때까지 기다려 주세요."); e.Cancel = true; return; } if (!Discard()) { e.Cancel = true; return; } timer.Stop(); stop.Cancel(); };
        PreviewKeyDown += (_, e) => { if (e.Key == Key.Escape) Close(); else if (e.Key == Key.S && Keyboard.Modifiers == ModifierKeys.Control && Save.IsEnabled && !busy) SaveClick(null, null); };
        Loaded += async (_, _) => { if (Environment.GetCommandLineArgs().Contains("--test")) return; Rebuild(); await Refresh(); BeginRange(initial ?? []); timer.Start(); };
        timer.Tick += async (_, _) => { if (!busy && !dirty && chosen.Length == 0 && Vault.Linked && IsVisible && WindowState != WindowState.Minimized) await Refresh(); };
    }
    void MoveWindow(object sender, MouseButtonEventArgs e)
    {
        if (e.ChangedButton == MouseButton.Left && e.LeftButton == MouseButtonState.Pressed)
            DragMove();
    }
    void CloseClick(object sender, RoutedEventArgs e) => Close();
    bool Ask(string s) => MessageBox.Show(this, s, "Dusk", MessageBoxButton.YesNo, MessageBoxImage.Question, MessageBoxResult.No) == MessageBoxResult.Yes;
    bool Discard() => !dirty || Ask("저장하지 않은 변경 사항을 버릴까요?");
    void Info(string s)
    {
        Status.Text = s;
        Status.ToolTip = s;
    }
    void Rebuild(string id = null, Entry focus = null)
    {
        loading = true;
        Year.Text = date.ToString("yyyy년");
        Date.Text = date.ToString("M월 d일 ddd", new CultureInfo("ko-KR"));
        var entries = local.Concat(online).Where(e => e.Hits(date)).OrderByDescending(e => e.All).ThenBy(e => e.Start).ToList();
        Rows.ItemsSource = entries;
        string holiday = Holidays.Name(date);
        Count.Text = "일정  " + entries.Count + (holiday == null ? "" : "     ·     " + holiday + (date.Year > 2027 ? " (예정)" : ""));
        Count.Foreground = holiday == null ? (Brush)Resources["Muted"] : Brushes.LightPink;
        Date.Foreground = holiday == null ? Brushes.White : Brushes.LightPink;
        Empty.Visibility = entries.Count == 0 ? Visibility.Visible : Visibility.Collapsed;
        Link.Content = Vault.Linked ? "Google 연결 해제" : "Google 연결";
        Select(focus ?? (id == null ? null : entries.Find(e => e.Id == id)) ?? entries.FirstOrDefault());
    }
    void Select(Entry e)
    {
        loading = true;
        current = e;
        chosen = [];
        mode = ScheduleMode.Span;
        submitted.Clear();
        ModePanel.IsEnabled = true;
        Rows.SelectedItem = e;
        newId = Guid.NewGuid().ToString("N");
        var a = e?.Start ?? date.AddHours(9);
        var b = e?.End ?? date.AddHours(10);
        all = e?.All ?? false;
        D1.Text = a.ToString("yyyy-MM-dd");
        D2.Text = (all ? b.AddDays(-1) : b).ToString("yyyy-MM-dd");
        T1.Text = a.ToString("HH:mm");
        T2.Text = b.ToString("HH:mm");
        Subject.Text = e?.Title ?? "";
        Place.Text = e?.Place ?? "";
        Memo.Text = e?.Memo ?? "";
        Heading.Text = e == null ? "새 일정" : e.Online ? (e.Repeat ? "반복 일정 · 이번 회차" : "Google 일정") : "PC 일정";
        bool read = e != null && e.Kind != "default";
        foreach (var box in new[] { Subject, D1, D2, T1, T2, Place, Memo })
            box.IsReadOnly = read;
        All.IsEnabled = !read;
        Save.IsEnabled = !read && (e?.Online != true || loaded);
        Remove.IsEnabled = e != null && Save.IsEnabled;
        Save.Content = (e?.Online ?? Vault.Linked) ? "Google에 저장" : "이 PC에 저장";
        Copy.Visibility = e != null && !e.Online && loaded ? Visibility.Visible : Visibility.Collapsed;
        if (read)
            Heading.Text = "특수 일정 · 읽기 전용";
        ShowTime();
        dirty = loading = false;
        UpdatePlan();
    }
    void ShowTime()
    {
        All.Content = all ? "✓ 종일" : "종일";
        All.Foreground = all ? (Brush)Resources["Accent"] : Brushes.White;
        T1.Visibility = T2.Visibility = all ? Visibility.Collapsed : Visibility.Visible;
    }
    void Toggle(object o, RoutedEventArgs args)
    {
        all = !all;
        ShowTime();
        dirty = true;
    }
    void Selected(object o, SelectionChangedEventArgs args)
    {
        if (loading)
            return;
        if (Discard())
            Select(Rows.SelectedItem as Entry);
        else
        {
            loading = true;
            Rows.SelectedItem = current;
            loading = false;
        }
    }
    void NewClick(object o, RoutedEventArgs args)
    {
        if (Discard())
        {
            Select(null);
            Subject.Focus();
        }
    }
    async Task Guard(Func<Task> fn)
    {
        if (busy)
            return;
        busy = true;
        Body.IsEnabled = Link.IsEnabled = Reload.IsEnabled = false;
        try
        {
            await fn();
        }
        catch (UserError e) { Info(e.Message); }
        catch (Google.Apis.Auth.OAuth2.Responses.TokenResponseException) { Info("Google 승인이 만료되었거나 거부됐습니다. 다시 연결하세요."); }
        catch (OperationCanceledException) { Info("시간이 초과됐습니다. 새로고침으로 저장 상태를 확인하세요."); }
        catch (Exception e) { Info("처리하지 못했습니다. 연결과 파일 권한을 확인하세요. (" + e.GetType().Name + ")"); }
        finally { busy = false; Body.IsEnabled = Link.IsEnabled = Reload.IsEnabled = true; Link.Content = Vault.Linked ? "Google 연결 해제" : "Google 연결"; }
    }
    async Task Fetch(string focus = null)
    {
        if (Vault.Linked)
        {
            Info("기본 캘린더를 불러오는 중…");
            await cloud.Connect(false, stop.Token);
            var list = await cloud.Month(date);
            online = list;
            loaded = true;
            Data.MarkMonth(date, list);
            Info("Google 기본 캘린더  ·  동기화 완료  " + DateTime.Now.ToString("HH:mm"));
        }
        else
            Info("이 PC에 저장 중  ·  Google 계정을 연결할 수 있습니다.");
        Rebuild(focus);
    }
    Task Refresh() => Guard(() => Fetch(current?.Id));
    async void RefreshClick(object o, RoutedEventArgs args)
    {
        if (Discard())
            await Refresh();
    }
    async void Navigate(DateTime target)
    {
        if (!Discard() || busy)
            return;
        if (date.Month != target.Month || date.Year != target.Year)
        {
            online.Clear();
            loaded = false;
        }
        date = target;
        Rebuild();
        if (!loaded)
            await Refresh();
    }
    void Prev(object o, RoutedEventArgs args) => Navigate(date.AddDays(-1));
    void Next(object o, RoutedEventArgs args) => Navigate(date.AddDays(1));
    void Today(object o, RoutedEventArgs args) => Navigate(DateTime.Today);
    async void Connect(object o, RoutedEventArgs args)
    {
        if (!Discard())
            return;
        if (Vault.Linked)
        {
            if (!Ask("이 PC에 저장된 연결 정보를 지울까요? Google 일정은 유지됩니다."))
                return;
            await Guard(async () => { cloud.Forget(); Data.Clear(); loaded = false; online.Clear(); await Fetch(); });
            return;
        }
        var file = new OpenFileDialog { Title = "Google Cloud 데스크톱 앱 OAuth JSON 선택", Filter = "OAuth JSON|*.json" };
        if (file.ShowDialog(this) != true)
            return;
        if (!Ask("이 파일의 Google 앱에 기본 일정 관리 권한을 요청합니다. 브라우저에서 계정을 승인할까요?"))
            return;
        await Guard(async () =>
        {
            Vault.Configure(file.FileName);
            Info("브라우저에서 계정을 승인하세요. 창을 닫으면 취소됩니다.");
            using var wait = CancellationTokenSource.CreateLinkedTokenSource(stop.Token);
            wait.CancelAfter(TimeSpan.FromMinutes(4));
            await cloud.Connect(true, wait.Token);
            await Fetch();
        });
    }
    async Task Write(bool delete, bool copy)
    {
        var old = current;
        Entry e = old;
        if (delete)
        {
            if (old == null || !Ask((old.Online ? "Google 캘린더" : "이 PC") + "에서 ‘" + old.Caption + "’ 일정을 삭제할까요?" + (old.Repeat ? " 이번 회차만 삭제됩니다." : "")))
                return;
        }
        else
        {
            e = new EventDraft(Subject.Text, D1.Text, T1.Text, D2.Text, T2.Text, all, Place.Text, Memo.Text).Build(old);
            if (copy && !Ask("현재 내용을 Google에 새 일정으로 복사할까요? PC 원본은 유지됩니다."))
                return;
        }
        var plan = SchedulePlan.Create(e, old == null ? mode : ScheduleMode.Span, chosen);
        e = plan.Items[0];
        if (plan.Items.Count > 1)
        {
            var summary = plan.Rule == null ? "개별 일정 " + plan.Items.Count + "건" : (mode == ScheduleMode.Daily ? "매일" : "평일") + " 반복 " + plan.Items.Count + "회";
            var detail = plan.Items.Count <= 12 ? string.Join(", ", plan.Items.Select(x => x.Start.ToString("M/d"))) : plan.Items[0].Start.ToString("yyyy-MM-dd") + " – " + plan.Items[^1].Start.ToString("yyyy-MM-dd");
            if (!Ask($"{summary} · {detail}\n{(Vault.Linked ? "Google" : "이 PC")}에 저장할까요?"))
                return;
        }
        if (copy || (old?.Online ?? Vault.Linked))
        {
            if (!loaded)
                throw new UserError("Google 일정을 먼저 새로고침하세요.");
            Info("Google에 변경 사항을 반영하는 중…");
            var focus = await SaveGoogle(plan, old, delete);
            dirty = false;
            online.Clear();
            loaded = false;
            var original = date;
            if (!delete)
                date = e.Start.Date;
            Rebuild();
            try
            {
                await Fetch(delete ? null : focus);
                if (original.Month != date.Month || original.Year != date.Year)
                    Data.MarkMonth(original, await cloud.Month(original));
            }
            catch { Info("변경은 반영됐지만 목록을 가져오지 못했습니다. 새로고침하세요."); }
        }
        else
        {
            var next = local.ToList();
            if (old != null)
                next.RemoveAt(local.FindIndex(v => ReferenceEquals(v, old)));
            if (!delete)
                next.AddRange(plan.Items);
            Data.Persist(next);
            local = next;
            if (!delete)
            {
                if (e.Start.Month != date.Month || e.Start.Year != date.Year)
                {
                    online.Clear();
                    loaded = false;
                }
                date = e.Start.Date;
            }
            Rebuild(null, delete ? null : e);
            Info(delete ? "PC 일정이 삭제됐습니다." : "이 PC에 저장했습니다.");
            if (!loaded && Vault.Linked)
                await Fetch();
        }
    }
    async void SaveClick(object o, RoutedEventArgs args) => await Guard(() => Write(false, false));
    async void DeleteClick(object o, RoutedEventArgs args) => await Guard(() => Write(true, false));
    async void CopyClick(object o, RoutedEventArgs args) => await Guard(() => Write(false, true));
}
