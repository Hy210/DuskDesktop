using System.IO;
using System.Net.Http;
using System.Text.Json.Nodes;
using System.Windows;
using System.Windows.Media;
using System.Windows.Media.Imaging;
namespace Dusk;

class Tests
{
    static void Verify(bool ok)
    {
        if (!ok)
            throw new Exception("test failed");
    }
    public static int Run()
    {
        var root = Path.Combine(Path.GetTempPath(), "DuskTest" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        Data.Root = Data.Cache = root;
        try
        {
            var client = Vault.ClientSettings("""{"installed":{"client_id":"test","client_secret":"demo"}}""");
            Verify((string)JsonNode.Parse(client)["client_id"] == "test");
            try
            {
                Vault.ClientSettings("""{"web":{"client_id":"test","client_secret":"demo"}}""");
                Verify(false);
            }
            catch (UserError) { }
            using (var embedded = typeof(Vault).Assembly.GetManifestResourceStream("Dusk.GoogleDesktop"))
                if (embedded != null)
                    Vault.ClientSettings(new StreamReader(embedded).ReadToEnd());
            Verify(Holidays.Name(new DateTime(2027,5,3)) == "대체공휴일 · 노동절");
            Verify(Holidays.Name(new DateTime(2026,7,17)) == "제헌절");
            Verify(Holidays.Name(new DateTime(2026,12,21)) == null);
            var d = new DateTime(2026, 12, 21);
            File.WriteAllText(Path.Combine(root, "20261221.txt"), "09:00 – 10:00   주간 디자인 리뷰");
            var local = Data.Load();
            Verify(local.Count == 1);
            local.Add(new(null, null, "저녁 산책", d.AddHours(19), d.AddHours(20), false, "한강공원"));
            Data.Persist(local);
            Verify(Data.Load().Count == 2);
            var c = new Cloud();
            int count = 0;
            c.Fake = async req =>
            {
                count++;
                var path = req.RequestUri.PathAndQuery;
                string body = req.Content == null ? "" : await req.Content.ReadAsStringAsync();
                var result = new HttpResponseMessage(System.Net.HttpStatusCode.OK);
                if (req.Method == HttpMethod.Get)
                {
                    Verify(path.Contains("primary/events") && path.Contains("timeMin"));
                    result.Content = new StringContent(path.Contains("pageToken") ? """{"items":[{"id":"123","etag":"\"a\"","summary":"프로젝트 회의","start":{"dateTime":"2026-12-21T05:00:00Z"},"end":{"dateTime":"2026-12-21T06:00:00Z"}}]}""" : """{"nextPageToken":"p2","items":[{"id":"456","etag":"\"b\"","summary":"기념일","start":{"date":"2026-12-21"},"end":{"date":"2026-12-22"}}]}""");
                }
                else if (req.Method == HttpMethod.Post)
                {
                    Verify(JsonNode.Parse(body)["id"].ToString() == "test123");
                    result.Content = new StringContent("{}");
                }
                else
                {
                    Verify(req.Headers.IfMatch.ToString() == "\"a\"" && path.EndsWith("/123"));
                    if (count == 6)
                        result.StatusCode = System.Net.HttpStatusCode.PreconditionFailed;
                    else if (req.Method == HttpMethod.Patch)
                    {
                        Verify(JsonNode.Parse(body)["summary"].ToString() == "수정");
                        result.Content = new StringContent("{}");
                    }
                    else
                        result.StatusCode = System.Net.HttpStatusCode.NoContent;
                }
                return result;
            };
            var rows = c.Month(d).GetAwaiter().GetResult();
            Verify(rows.Count == 2 && rows[0].All && rows[0].Hits(d) && !rows[0].Hits(d.AddDays(1)));
            c.Save(local[0], false, "test123").GetAwaiter().GetResult();
            c.Save(rows[1] with
            {
                Title = "수정"
            }, false, null).GetAwaiter().GetResult();
            c.Save(rows[1], true, null).GetAwaiter().GetResult();
            bool conflict = false;
            try
            {
                c.Save(rows[1], false, null).GetAwaiter().GetResult();
            }
            catch (UserError) { conflict = true; }
            Verify(conflict && count == 6);
            Data.MarkMonth(d, rows);
            Verify(File.ReadAllText(Data.Mark(d))[20] == '1');
            var picked = SchedulePlan.Parse("20261221,20261223,20261225");
            var item = local[0] with
            {
                End = d.AddDays(6).AddHours(10)
            };
            Verify(SchedulePlan.Create(item, ScheduleMode.Span, []).Items.Count == 1);
            var daily = SchedulePlan.Create(item, ScheduleMode.Daily, []);
            var week = SchedulePlan.Create(item, ScheduleMode.Weekdays, []);
            Verify(daily.Items.Count == 7 && daily.Rule == "RRULE:FREQ=DAILY;COUNT=7");
            Verify(week.Items.Count == 5 && week.Items[^1].Start.Day == 25);
            Verify(SchedulePlan.Create(item, ScheduleMode.Individual, picked).Items.Select(e => e.Start.Date).SequenceEqual(picked));
            Verify(SchedulePlan.Parse("20261230-20270103").Length == 5);
            var weekend = item with
            {
                Start = d.AddDays(5).AddHours(9)
            };
            bool rejected = false;
            try
            {
                SchedulePlan.Create(weekend, ScheduleMode.Weekdays, []);
            }
            catch (UserError) { rejected = true; }
            Verify(rejected);
            var payloads = new List<JsonNode>();
            c.Fake = async req => { payloads.Add(JsonNode.Parse(await req.Content.ReadAsStringAsync())); return new HttpResponseMessage(System.Net.HttpStatusCode.OK) { Content = new StringContent("{}") }; };
            c.Save(week.Items[0], false, "abcd1", null, week.Rule).GetAwaiter().GetResult();
            Verify(payloads[0]["recurrence"][0].ToString() == "RRULE:FREQ=WEEKLY;BYDAY=MO,TU,WE,TH,FR;COUNT=5" && payloads[0]["start"]["timeZone"] != null);
            var travel = new Entry(null, null, "제주도 여행", d.AddDays(-10), d.AddDays(-5), true);
            c.Save(travel, false, "abcd2").GetAwaiter().GetResult();
            Verify(payloads[1]["end"]["date"].ToString() == "2026-12-16");
            var app = new Application();
            var w = new Desk(d, 0);
            w.WindowStartupLocation = WindowStartupLocation.Manual;
            w.Left = -10000;
            w.Top = -10000;
            w.Show();
            w.TestLocal();
            w.Preview(rows);
            w.TestRange();
            w.Measure(new Size(880, 678));
            w.Arrange(new Rect(0, 0, 880, 678));
            w.UpdateLayout();
            var img = new RenderTargetBitmap(880, 678, 96, 96, PixelFormats.Pbgra32);
            img.Render((Visual)w.Content);
            var png = new PngBitmapEncoder();
            png.Frames.Add(BitmapFrame.Create(img));
            using (var f = File.Create("Studio.png"))
                png.Save(f);
            foreach (int i in new[] { 3, 8, 8, 11, 15, 16, 16, 16, 23, 28, 30 })
            {
                var date = new DateTime(2026, 12, i);
                rows.Add(new("demo", "test", "예시", date.AddHours(10), date.AddHours(11), false));
            }
            rows.Add(travel);
            rows.Add(new(null, null, "휴가", d.AddDays(1), d.AddDays(4), true));
            for(int i=0;i<3;i++) rows.Add(new("demo","test",new[]{"가족 모임","친구들과 점심","저녁 산책"}[i],d.AddDays(4).AddHours(10+i*3),d.AddDays(4).AddHours(11+i*3),false));
            Data.MarkMonth(d, rows);
            File.WriteAllText("fixture-path.txt", root);
            File.WriteAllText("report.txt", "PASS legacy / local / pagination / all day / POST / PATCH / DELETE / If-Match 412 / dots / range / sparse / weekdays / daily / timezone");
            return 0;
        }
        catch (Exception ex) { File.WriteAllText("report.txt", ex.ToString()); return 1; }
    }
}
public partial class Desk
{
    internal void TestLocal()
    {
        Rebuild();
        Select(null);
        Subject.Text = "테스트";
        Write(false, false).GetAwaiter().GetResult();
        if (Data.Load().Count != 3 || !File.Exists(Path.Combine(Data.Root, "202612.dusklocal")))
            throw new Exception("local create");
        Subject.Text = "수정";
        Write(false, false).GetAwaiter().GetResult();
        if (!Data.Load().Any(e => e.Title == "수정"))
            throw new Exception("local edit");
        local.RemoveAll(e => e.Title == "수정");
        Data.Persist(local);
    }
    internal void TestRange()
    {
        BeginRange(SchedulePlan.Parse("20261221-20261225"));
        if (mode != ScheduleMode.Span || !all || D2.Text != "2026-12-25")
            throw new Exception("period draft");
        SetMode(WeekButton, null);
        Subject.Text = "디자인 스프린트";
        Save.Content = "Google에 저장";
        if (all || mode != ScheduleMode.Weekdays)
            throw new Exception("mode");
    }
    internal void Preview(List<Entry> list)
    {
        online = list;
        loaded = true;
        Rebuild("123");
        Link.Content = "Google 연결 해제";
        Info("미리보기  ·  예시 일정");
    }
}
