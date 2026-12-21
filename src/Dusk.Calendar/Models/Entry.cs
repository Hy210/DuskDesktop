namespace Dusk;

class UserError(string message) : Exception(message);
record Entry(string Id, string Tag, string Title, DateTime Start, DateTime End, bool All, string Place = "", string Memo = "", string Kind = "default", bool Repeat = false)
{
    public bool Online => Id != null;
    public string When => All ? "종일" : Start.ToString("HH:mm") + "  –  " + End.ToString("HH:mm");
    public string Caption => string.IsNullOrEmpty(Title) ? "(제목 없음)" : Title;
    public string Source => Online ? (Repeat ? "Google  ·  반복" : "Google") : "이 PC";
    public bool Hits(DateTime day) => Start < day.AddDays(1) && End > day;
}
