using System.IO;
using System.Net.Http;
using System.Net.Http.Headers;
using System.Text;
using System.Text.Json.Nodes;
using System.Globalization;
using Google.Apis.Auth.OAuth2;
using Google.Apis.Auth.OAuth2.Flows;

namespace Dusk;

class Cloud
{
    const string Endpoint = "https://www.googleapis.com/calendar/v3/calendars/primary/events";
    static readonly HttpClient Http = new() { Timeout = TimeSpan.FromSeconds(25) };
    UserCredential credential;
    internal Func<HttpRequestMessage, Task<HttpResponseMessage>> Fake = null;
    public async Task Connect(bool prompt, CancellationToken ct)
    {
        if (credential != null)
            return;
        var c = JsonNode.Parse(Vault.Read("client"));
        var flow = new PkceGoogleAuthorizationCodeFlow(new GoogleAuthorizationCodeFlow.Initializer
        {
            ClientSecrets = new ClientSecrets { ClientId = c["client_id"].ToString(), ClientSecret = c["client_secret"].ToString() },
            Scopes = new[] { "https://www.googleapis.com/auth/calendar.events.owned" },
            DataStore = new Vault(),
            Prompt = "consent"
        });
        if (prompt && !Vault.Linked)
        {
            var receiver = new LocalServerCodeReceiver("<html><meta charset='utf-8'><body style='background:#101326;color:#82f5ec;font:22px sans-serif;padding:10%'>DUSK &nbsp; / &nbsp; 편집기로 돌아가 연결 결과를 확인하세요.</body></html>");
            credential = await new AuthorizationCodeInstalledApp(flow, receiver).AuthorizeAsync("me", ct);
        }
        else
        {
            var token = await flow.LoadTokenAsync("me", ct) ?? throw new UserError("Google 연결이 필요합니다.");
            credential = new UserCredential(flow, "me", token);
        }
    }
    public void Forget()
    {
        credential = null;
        File.Delete(Vault.FileOf("token"));
    }
    async Task<JsonNode> Call(HttpMethod method, string path, JsonObject body = null, string tag = null)
    {
        using var req = new HttpRequestMessage(method, Endpoint + path);
        if (tag != null)
            req.Headers.IfMatch.Add(EntityTagHeaderValue.Parse(tag));
        if (body != null)
            req.Content = new StringContent(body.ToJsonString(), Encoding.UTF8, "application/json");
        if (Fake == null)
            req.Headers.Authorization = new AuthenticationHeaderValue("Bearer", await credential.GetAccessTokenForRequestAsync());
        using var res = Fake == null ? await Http.SendAsync(req) : await Fake(req);
        if (!res.IsSuccessStatusCode)
        {
            var content = await res.Content.ReadAsStringAsync();
            throw new UserError((int)res.StatusCode switch
            {
                401 => "Google 연결을 해제하고 다시 승인하세요.",
                403 when content.Contains("accessNotConfigured") || content.Contains("SERVICE_DISABLED") => "Google Cloud 프로젝트에서 Calendar API를 사용 설정하세요.",
                403 => "Google 권한 또는 API 사용 한도를 확인하세요.",
                404 or 410 or 412 => "다른 곳에서 변경되거나 삭제됐습니다. 새로고침 후 확인하세요.",
                409 => "이미 저장된 일정입니다. 새로고침하세요.",
                429 => "요청 한도에 도달했습니다. 잠시 뒤 다시 시도하세요.",
                _ => "Google 요청 실패 (" + (int)res.StatusCode + "). 새로고침으로 확인하세요."
            });
        }
        return res.StatusCode == System.Net.HttpStatusCode.NoContent ? null : JsonNode.Parse(await res.Content.ReadAsStringAsync());
    }
    static string Stamp(DateTime d) => d.ToUniversalTime().ToString("yyyy-MM-dd'T'HH:mm:ss'Z'", CultureInfo.InvariantCulture);
    static DateTime Parse(JsonNode n) => n["date"] != null ? DateTime.ParseExact(n["date"].ToString(), "yyyy-MM-dd", CultureInfo.InvariantCulture) : DateTimeOffset.Parse(n["dateTime"].ToString(), CultureInfo.InvariantCulture).LocalDateTime;
    static string Esc(string value) => Uri.EscapeDataString(value);
    public async Task<List<Entry>> Month(DateTime date)
    {
        var first = new DateTime(date.Year, date.Month, 1);
        var q = "?singleEvents=true&showDeleted=false&maxResults=2500&orderBy=startTime&timeMin=" + Esc(Stamp(first)) + "&timeMax=" + Esc(Stamp(first.AddMonths(1))) + "&fields=" + Esc("nextPageToken,items(id,etag,status,summary,start,end,location,description,eventType,recurringEventId)");
        List<Entry> rows = [];
        string token = null;
        do
        {
            var result = await Call(HttpMethod.Get, q + (token == null ? "" : "&pageToken=" + Esc(token)));
            foreach (var j in result["items"]?.AsArray() ?? new JsonArray())
            {
                if ((string)j["status"] == "cancelled" || j["start"] == null || j["end"] == null)
                    continue;
                rows.Add(new((string)j["id"], (string)j["etag"], (string)j["summary"] ?? "", Parse(j["start"]), Parse(j["end"]), j["start"]["date"] != null, (string)j["location"] ?? "", (string)j["description"] ?? "", (string)j["eventType"] ?? "default", j["recurringEventId"] != null));
            }
            token = (string)result["nextPageToken"];
        } while (!string.IsNullOrEmpty(token));
        return rows;
    }
    public async Task Save(Entry e, bool delete, string newId, Entry before = null, string rule = null)
    {
        bool update = e.Online;
        if (update && string.IsNullOrEmpty(e.Tag))
            throw new UserError("일정 버전이 없습니다. 새로고침하세요.");
        string path = update ? "/" + Esc(e.Id) : "";
        if (delete)
        {
            if (!update)
                throw new UserError("Google 일정이 아닙니다.");
            await Call(HttpMethod.Delete, path, null, e.Tag);
            return;
        }
        JsonObject Time(DateTime t) => e.All ? new()
        {
            ["date"] = t.ToString("yyyy-MM-dd", CultureInfo.InvariantCulture)
        } : new()
        {
            ["dateTime"] = Stamp(t)
        };
        var body = new JsonObject { ["summary"] = e.Title, ["start"] = Time(e.Start), ["end"] = Time(e.End), ["location"] = e.Place, ["description"] = e.Memo };
        if (!update && rule != null)
        {
            body["recurrence"] = new JsonArray(JsonValue.Create(rule));
            if (!e.All)
            {
                var zone = TimeZoneInfo.Local;
                if (!TimeZoneInfo.TryConvertWindowsIdToIanaId(zone.Id, out string iana))
                {
                    if (!zone.HasIanaId)
                        throw new UserError("시간대 변환에 실패했습니다. Windows 표준 시간대를 확인하세요.");
                    iana = zone.Id;
                }
                body["start"]["timeZone"] = iana;
                body["end"]["timeZone"] = iana;
            }
        }
        if (update && before != null)
        {
            if (e.Title == before.Title)
                body.Remove("summary");
            if (e.Place == before.Place)
                body.Remove("location");
            if (e.Memo == before.Memo)
                body.Remove("description");
            if (e.Start == before.Start && e.End == before.End && e.All == before.All)
            {
                body.Remove("start");
                body.Remove("end");
            }
            if (body.Count == 0)
                return;
        }
        if (!update)
            body["id"] = newId;
        await Call(update ? HttpMethod.Patch : HttpMethod.Post, path, body, e.Tag);
    }
}
