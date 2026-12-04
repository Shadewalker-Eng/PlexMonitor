using System.Security.Cryptography;
using System.Text;
using PlexMonitor;

bool demo = args.Contains("--demo");
using var instance = new Mutex(true, "Local\\PlexMonitor-CYD-Bridge" + (demo ? "-Demo" : ""), out bool firstInstance);
if (!firstInstance) { Console.WriteLine("The CYD bridge is already running for this Windows user."); return; }
string Option(string name, string fallback) { int i = Array.IndexOf(args, name); return i >= 0 && i + 1 < args.Length ? args[i + 1] : fallback; }
int port = int.Parse(Option("--port", "8787"));
if (port < 1024 || port > 65535) throw new ArgumentException("Port must be 1024..65535.");
string bind = Option("--bind", "0.0.0.0");
string folder = demo ? Path.Combine(Path.GetTempPath(), "PlexMonitor-CYD-Demo") : Path.Combine(PlexService.DefaultFolder, "CYD");
Directory.CreateDirectory(folder);
string keyPath = Path.Combine(folder, "bridge-key.txt");
if (!File.Exists(keyPath)) File.WriteAllText(keyPath, Convert.ToHexString(RandomNumberGenerator.GetBytes(24)));
string key = File.ReadAllText(keyPath).Trim();
if (key.Length < 24 || key.Length > 64 || key.Any(c => !char.IsAsciiLetterOrDigit(c))) throw new Exception("Bridge key must contain 24..64 ASCII letters/digits.");
var builder = WebApplication.CreateBuilder(Array.Empty<string>());
builder.WebHost.UseUrls($"http://{bind}:{port}");
builder.Logging.ClearProviders();
builder.Services.Configure<Microsoft.AspNetCore.Server.Kestrel.Core.KestrelServerOptions>(o => { o.Limits.MaxRequestBodySize = 1024; o.Limits.RequestHeadersTimeout = TimeSpan.FromSeconds(5); });
var app = builder.Build();
using var service = demo ? null : new PlexService();
var monitor = new CydMonitor(service, demo);
byte[] expected = SHA256.HashData(Encoding.UTF8.GetBytes(key));
app.Use(async (context, next) => {
    context.Response.Headers.CacheControl = "no-store";
    byte[] supplied = SHA256.HashData(Encoding.UTF8.GetBytes(context.Request.Headers["X-Monitor-Key"].ToString()));
    if (!CryptographicOperations.FixedTimeEquals(expected, supplied)) { context.Response.StatusCode = 401; return; }
    await next(context);
});
app.MapGet("/api/status", () => Results.Json(monitor.Snapshot));
app.MapPost("/api/start", async () => Results.Json(new { message = await monitor.Start() }));
Console.WriteLine($"PlexMonitor CYD bridge {System.Reflection.Assembly.GetExecutingAssembly().GetName().Version?.ToString(3)}{(demo ? " [DEMO - no Plex actions]" : "")}\nPort: {port}\nPairing key: {key}\nKey file: {keyPath}\nUse your PC's LAN IPv4 address in the CYD setup portal. Ctrl+C to stop.");
await monitor.Refresh();
var polling = Task.Run(async () => {
    using var timer = new PeriodicTimer(TimeSpan.FromSeconds(5));
    try { while (await timer.WaitForNextTickAsync(app.Lifetime.ApplicationStopping)) await monitor.Refresh(); }
    catch (OperationCanceledException) { }
});
await app.RunAsync();
await polling;
