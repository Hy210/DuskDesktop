using System.Globalization;
namespace Dusk;

enum ScheduleMode
{
    Span, Daily, Weekdays, Individual
}
record SchedulePlan(List<Entry> Items, string Rule)
{
    public static DateTime[] Parse(string data)
    {
        if (string.IsNullOrEmpty(data))
            return [];
        var days = new SortedSet<DateTime>();
        foreach (var part in data.Split(','))
        {
            var range = part.Split('-');
            if (range.Length > 2)
                throw new FormatException();
            DateTime Read(string s) => DateTime.ParseExact(s, "yyyyMMdd", CultureInfo.InvariantCulture);
            var a = Read(range[0]);
            var b = Read(range[^1]);
            if (b < a || a.Year < 1900 || b.Year > 9998 || (b - a).Days + days.Count >= 3660)
                throw new FormatException();
            for (var d = a; d <= b; d = d.AddDays(1))
                days.Add(d);
        }
        return days.ToArray();
    }
    public static bool Sparse(DateTime[] days) => days.Length > 1 && (days[^1] - days[0]).Days + 1 != days.Length;
    public static SchedulePlan Create(Entry draft, ScheduleMode mode, DateTime[] chosen)
    {
        if (mode == ScheduleMode.Span)
            return new([draft], null);
        DateTime start = draft.Start.Date, end = draft.All ? draft.End.AddDays(-1).Date : draft.End.Date;
        if (!draft.All && draft.End.TimeOfDay <= draft.Start.TimeOfDay)
            throw new UserError("반복·개별 일정은 같은 날 안에서 종료 시간을 시작보다 늦게 설정하세요.");
        var dates = mode == ScheduleMode.Individual && Sparse(chosen) ? chosen : Enumerable.Range(0, (end - start).Days + 1).Select(i => start.AddDays(i));
        var list = new List<Entry>();
        foreach (var d in dates)
        {
            if (mode == ScheduleMode.Weekdays && d.DayOfWeek is DayOfWeek.Saturday or DayOfWeek.Sunday)
                continue;
            var a = d + draft.Start.TimeOfDay;
            var b = draft.All ? d.AddDays(1) : d + draft.End.TimeOfDay;
            if (!draft.All && (TimeZoneInfo.Local.IsInvalidTime(a) || TimeZoneInfo.Local.IsInvalidTime(b)))
                throw new UserError("현지에서 존재하지 않는 시각이 포함되어 있습니다.");
            list.Add(draft with
            {
                Start = a,
                End = b,
                Repeat = mode != ScheduleMode.Individual
            });
        }
        if (list.Count == 0)
            throw new UserError("선택 기간에 평일이 없습니다.");
        string rule = mode switch
        {
            ScheduleMode.Daily => "RRULE:FREQ=DAILY;COUNT=" + list.Count,
            ScheduleMode.Weekdays => "RRULE:FREQ=WEEKLY;BYDAY=MO,TU,WE,TH,FR;COUNT=" + list.Count,
            _ => null
        };
        return new(list, rule);
    }
}
