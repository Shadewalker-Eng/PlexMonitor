using System.Net;
using PlexMonitor;

int checks=0;
void Check(bool condition,string description) { if(!condition) throw new Exception(description); checks++; }
string folder=Path.Combine(AppContext.BaseDirectory,"fixtures-"+Guid.NewGuid().ToString("N"));
Directory.CreateDirectory(folder);
var handler=new FixtureHandler();
using var plex=new PlexService(folder,handler);
// A nonexistent service ensures tests never launch a Plex executable or service.
plex.Save(new MonitorSettings { ServiceName="PlexMonitorFixtureDoesNotExist", AutoRecover=false });
var monitor=new CydMonitor(plex,false);
await monitor.Refresh();
var status=monitor.Snapshot;
Check(status.Online && status.Server=="Fixture Server", "server identity");
Check(status.SessionCount==10 && status.Sessions.Length==8, "bounded sessions preserve total");
Check(status.Sessions[0].Title.Length==160, "bounded titles");
Check(status.Sessions[0].User=="Alice" && status.Sessions[0].State=="paused", "session metadata");
Check(status.LocalMbps==1 && status.RemoteMbps==2, "60 second decimal Mbps conversion");
Check(status.History.Length==12 && status.History.Sum()==36, "5 second total history");
handler.Mode="no-bandwidth"; await monitor.Refresh();
Check(monitor.Snapshot.LocalMbps==null && monitor.Snapshot.History.Length==0, "failed bandwidth clears old values");
handler.Mode="auth"; await monitor.Refresh();
Check(monitor.Snapshot.AuthRequired && !monitor.Snapshot.Online, "auth distinguished from offline");
Check(monitor.Snapshot.Sessions.Length==0, "auth failure clears sessions");
handler.Mode="offline"; await monitor.Refresh();
Check(!monitor.Snapshot.Online && !monitor.Snapshot.AuthRequired && monitor.Snapshot.LocalMbps==null, "offline clears telemetry");
handler.Mode="empty"; await monitor.Refresh();
Check(monitor.Snapshot.Online && monitor.Snapshot.SessionCount==0, "idle is online");
var demo=new CydMonitor(null,true); await demo.Refresh();
Check(demo.Snapshot.Online && !demo.Snapshot.AutoRecover && demo.Snapshot.SessionCount==2, "isolated demo");
Check(await demo.Start()=="Demo: start simulated", "demo never starts Plex");
Console.WriteLine($"PASS: {checks} CYD telemetry checks.");

sealed class FixtureHandler : HttpMessageHandler
{
    public string Mode="normal";
    protected override Task<HttpResponseMessage> SendAsync(HttpRequestMessage request,CancellationToken ct)
    {
        if(Mode=="offline") throw new HttpRequestException("Fixture offline");
        if(Mode=="auth") return Task.FromResult(new HttpResponseMessage(HttpStatusCode.Unauthorized));
        string path=request.RequestUri!.AbsolutePath;
        if(Mode=="no-bandwidth" && path.Contains("bandwidth")) throw new HttpRequestException("Fixture bandwidth unavailable");
        long now=DateTimeOffset.UtcNow.ToUnixTimeSeconds();
        string xml=path switch {
            "/" => "<MediaContainer friendlyName='Fixture Server'/>",
            "/status/sessions" => "<MediaContainer>"+(Mode=="empty" ? "" : string.Concat(Enumerable.Repeat($"<Video title='{new string('x',200)}' duration='120000' viewOffset='60000'><User title='Alice'/><Player state='paused'/></Video>",10)))+"</MediaContainer>",
            "/statistics/bandwidth" => $"<MediaContainer><StatisticsBandwidth at='{now-10}' bytes='7500000' lan='1' timespan='6'/><StatisticsBandwidth at='{now-10}' bytes='15000000' lan='0' timespan='6'/></MediaContainer>",
            _ => "<MediaContainer/>"
        };
        return Task.FromResult(new HttpResponseMessage(HttpStatusCode.OK){Content=new StringContent(xml)});
    }
}
