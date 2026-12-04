using PlexMonitor;

record Session(string Title, string User, string State, string Mode, long Position, long Duration);
record Telemetry(string Server, string State, bool Online, bool AuthRequired, bool AutoRecover, long UpdatedAt,
    Session[] Sessions, int SessionCount, double? LocalMbps, double? RemoteMbps, double[] History, string Message);

sealed class CydMonitor(PlexService? plex, bool demo)
{
    readonly SemaphoreSlim gate = new(1, 1);
    string server = "Plex Media Server";
    Telemetry snapshot = new("Plex Media Server", "Checking", false, false, false, 0, [], 0, null, null, [], "Connecting");
    public Telemetry Snapshot => Volatile.Read(ref snapshot);

    public async Task Refresh()
    {
        await gate.WaitAsync();
        try {
            long now = DateTimeOffset.UtcNow.ToUnixTimeSeconds();
            if (demo) { Volatile.Write(ref snapshot, new("Living Room Plex", "Running", true, false, false, now,
                [new("The Expanse - Remember the Cant", "Alex", "playing", "Direct play", 1230000, 2700000), new("Kind of Blue - So What", "Sam", "paused", "Transcoding", 85000, 562000)],
                2, 12.4, 3.2, [2, 5, 3, 9, 12, 6, 10, 15, 8, 11, 14, 15.6], "Demo data")); return; }
            string state;
            try { state = await plex!.State(); }
            catch { state = "Unknown"; }
            bool online = false, auth = false;
            string message = "";
            Session[] sessions = [];
            int count = 0;
            double? local = null, remote = null;
            double[] history = [];
            try { await plex!.Get("/identity"); online = true; }
            catch (UnauthorizedAccessException) { auth = true; message = "Check Plex owner token"; }
            catch { message = "Plex is not responding"; }
            if (online) {
                try {
                    server = PlexTelemetry.ServerName(await plex!.Get("/")) ?? server;
                    var all = PlayingSession.Parse(await plex.Get("/status/sessions"));
                    count = all.Count;
                    sessions = all.Take(8).Select(s => new Session(Clip(s.Title), Clip(s.User), Clip(s.State), Clip(s.Mode), s.Position, s.Duration)).ToArray();
                } catch (UnauthorizedAccessException) { auth = true; message = "Check Plex owner token"; }
                catch { message = "Now Playing unavailable"; }
                try {
                    var bw = BandwidthData.Parse(await plex!.Get($"/statistics/bandwidth?timespan=6&at%3E={now-60}&at%3C={now}"), now);
                    local = Math.Round(bw.LocalMbps, 2); remote = Math.Round(bw.RemoteMbps, 2);
                    history = bw.Local.Zip(bw.Remote, (l, r) => Math.Round(l + r, 2)).ToArray();
                } catch { if (message == "") message = "Bandwidth unavailable"; }
            }
            if (!online && state == "Stopped" && plex!.Settings.AutoRecover) {
                try { message = await plex.Start(); } catch { message = "Start failed; check permissions/settings"; }
            }
            Volatile.Write(ref snapshot, new(server, state, online, auth, plex!.Settings.AutoRecover, now, sessions, count, local, remote, history, message));
        } finally { gate.Release(); }
    }
    static string Clip(string s) => s.Length > 160 ? s[..160] : s;
    public async Task<string> Start()
    {
        await gate.WaitAsync();
        try {
            if (demo) return "Demo: start simulated";
            if (await plex!.State() != "Stopped") return "Plex is running, starting, or its state is unknown";
            return await plex.Start();
        } catch { return "Start failed; check permissions/settings"; }
        finally { gate.Release(); }
    }
}
