using System.IO;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json.Nodes;
using Google.Apis.Util.Store;
using Newtonsoft.Json;
namespace Dusk;

class Vault : IDataStore
{
    public static readonly string Root = AppPaths.Auth;
    public static string FileOf(string name) => Path.Combine(Root, name + ".bin");
    public static void Write(string name, string value)
    {
        Directory.CreateDirectory(Root);
        var path = FileOf(name);
        var temp = path + Guid.NewGuid().ToString("N");
        File.WriteAllBytes(temp, ProtectedData.Protect(Encoding.UTF8.GetBytes(value), null, DataProtectionScope.CurrentUser));
        File.Move(temp, path, true);
    }
    public static string Read(string name) => Encoding.UTF8.GetString(ProtectedData.Unprotect(File.ReadAllBytes(FileOf(name)), null, DataProtectionScope.CurrentUser));
    public static bool Linked => !Environment.GetCommandLineArgs().Contains("--test") && File.Exists(FileOf("token"));
    public Task StoreAsync<T>(string key, T value)
    {
        Write("token", JsonConvert.SerializeObject(value));
        return Task.CompletedTask;
    }
    public Task<T> GetAsync<T>(string key) => Task.FromResult(Linked ? JsonConvert.DeserializeObject<T>(Read("token")) : default);
    public Task DeleteAsync<T>(string key) => ClearAsync();
    public Task ClearAsync()
    {
        File.Delete(FileOf("token"));
        return Task.CompletedTask;
    }
    internal static string ClientSettings(string json)
    {
        var j = JsonNode.Parse(json)?["installed"];
        if (string.IsNullOrWhiteSpace((string)j?["client_id"]) || string.IsNullOrWhiteSpace((string)j?["client_secret"]))
            throw new UserError("Google 데스크톱 앱 설정이 올바르지 않습니다.");
        return j.ToJsonString();
    }
    public static void PrepareLogin()
    {
        using var stream = typeof(Vault).Assembly.GetManifestResourceStream("Dusk.GoogleDesktop");
        if (stream == null)
        {
            if (File.Exists(FileOf("client")))
                return;
            throw new UserError("Google 로그인이 설정되지 않은 빌드입니다. README의 Google 연결 안내를 확인하세요.");
        }
        using var reader = new StreamReader(stream);
        Write("client", ClientSettings(reader.ReadToEnd()));
    }
}
