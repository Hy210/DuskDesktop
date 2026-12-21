using System.Globalization;
namespace Dusk;

sealed record EventDraft(string Title, string FromDate, string FromTime, string ToDate, string ToTime, bool AllDay, string Place, string Memo)
{
    DateTime ReadDate(string d, string t)
    {
        if (!DateTime.TryParseExact(d.Trim() + " " + (AllDay ? "00:00" : t.Trim()), "yyyy-MM-dd HH:mm", CultureInfo.InvariantCulture, DateTimeStyles.None, out var value) || value.Year < 1900 || value.Year > 9998)
            throw new UserError("날짜와 시간을 확인하세요. 예시 2026-12-21 09:00");
        if (!AllDay && TimeZoneInfo.Local.IsInvalidTime(value))
            throw new UserError("현지 시간대에 존재하지 않는 시각입니다.");
        return value;
    }

    public Entry Build(Entry old)
    {
        DateTime a = ReadDate(FromDate, FromTime), b = ReadDate(ToDate, ToTime);
        if (AllDay)
            b = b.AddDays(1);
        if (b <= a || b - a > TimeSpan.FromDays(3660))
            throw new UserError("종료 시각은 시작 이후로, 기간은 10년 이내로 입력하세요.");
        if (string.IsNullOrWhiteSpace(Title))
            throw new UserError("제목을 입력하세요.");
        return new(old?.Id, old?.Tag, Title.Trim(), a, b, AllDay, Place, Memo);

    }
}
