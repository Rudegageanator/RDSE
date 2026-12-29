using System;
using System.Diagnostics;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Text;
using System.Windows.Forms;

[assembly: AssemblyTitle("Demons Souls in Unreal")]
[assembly: AssemblyDescription("For your own computers only")]
[assembly: AssemblyVersion("1.0.0.0")]

static class Start
{
	[DllImport("user32.dll")] static extern bool SetForegroundWindow(IntPtr w);
	[DllImport("user32.dll")] static extern bool ShowWindow(IntPtr w, int how);

	internal static bool Swap(string root)
	{
		string neu = Path.Combine(root, "Launcher.update"), exe = Path.Combine(root, "Launcher.exe"), part = exe + ".part", old = Path.Combine(root, "Launcher.old");
		try
		{
			try { if (File.Exists(old)) File.Delete(old); } catch (Exception) { old = Path.Combine(root, "Launcher.old" + DateTime.Now.Ticks); }
			if (!File.Exists(neu) || Same(neu, exe)) return false;
			System.Reflection.AssemblyName.GetAssemblyName(neu);
			File.Copy(neu, part, true); bool had = File.Exists(exe); if (had) File.Move(exe, old);
			try { File.Move(part, exe); } catch (Exception) { if (had && !File.Exists(exe)) File.Move(old, exe); return false; }
			return true;
		}
		catch (Exception) { return false; }
	}
	static bool Same(string a, string b)
	{
		if (!File.Exists(b)) return false; byte[] x = File.ReadAllBytes(a), y = File.ReadAllBytes(b); if (x.Length != y.Length) return false;
		for (int i = 0; i < x.Length; ++i) if (x[i] != y[i]) return false; return true;
	}

	[STAThread]
	static int Main(string[] a) { int r = Run(a); string root = Path.GetDirectoryName(Assembly.GetExecutingAssembly().Location); Swap(root); if (game != null) Stay(root); return r; }
	static Process game;
	static string Text(string f) { try { return File.Exists(f) ? File.ReadAllText(f).Trim() : ""; } catch (Exception) { return ""; } }
	static int Ping(string u, string key)
	{
		try { System.Net.ServicePointManager.SecurityProtocol = System.Net.SecurityProtocolType.Tls12; System.Net.HttpWebRequest r = (System.Net.HttpWebRequest)System.Net.WebRequest.Create(u); r.UserAgent = "RDSE"; r.Timeout = 15000; r.Headers["Authorization"] = "Bearer " + key; using (System.Net.HttpWebResponse w = (System.Net.HttpWebResponse)r.GetResponse()) return (int)w.StatusCode; }
		catch (System.Net.WebException e) { System.Net.HttpWebResponse w = e.Response as System.Net.HttpWebResponse; if (w == null) return 0; using (w) return (int)w.StatusCode; } catch (Exception) { return 0; }
	}
	static bool Safe(string u) { Uri a; return Uri.TryCreate(u, UriKind.Absolute, out a) && a.Scheme == "https" && a.UserInfo == "" && (a.Host == "rudeengines.app" || a.Host.EndsWith(".rudeengines.app")); }
	static bool Pass(string root, out string net, out string pass)
	{
		net = Text(Path.Combine(root, "online.txt")).TrimEnd('/'); if (net == "") net = "https://online.rudeengines.app"; pass = ""; string key = System.Text.RegularExpressions.Regex.Match(Text(Path.Combine(root, "account.json")), "\"Token\"\\s*:\\s*\"([^\"]+)\"").Groups[1].Value; if (!Safe(net) || key == "") return false;
		try
		{
			System.Net.ServicePointManager.SecurityProtocol = System.Net.SecurityProtocolType.Tls12; System.Net.HttpWebRequest r = (System.Net.HttpWebRequest)System.Net.WebRequest.Create(net + "/ticket"); r.UserAgent = "RDSE"; r.Timeout = r.ReadWriteTimeout = 5000; r.Method = "POST"; r.ContentType = "application/json"; r.Headers["Authorization"] = "Bearer " + key; byte[] d = Encoding.UTF8.GetBytes("{}"); r.ContentLength = d.Length;
			using (Stream o = r.GetRequestStream()) o.Write(d, 0, d.Length); using (System.Net.WebResponse a = r.GetResponse()) using (StreamReader t = new StreamReader(a.GetResponseStream(), Encoding.UTF8)) pass = System.Text.RegularExpressions.Regex.Match(t.ReadToEnd(), "\"ticket\"\\s*:\\s*\"([^\"]+)\"").Groups[1].Value; return pass != "";
		}
		catch (Exception) { return false; }
	}
	static void Stay(string root)
	{
		DateTime t0 = DateTime.UtcNow; string ver = Text(Path.Combine(root, "version.txt")), u = Text(Path.Combine(root, "update.txt")), key = System.Text.RegularExpressions.Regex.Match(Text(Path.Combine(root, "account.json")), "\"Token\"\\s*:\\s*\"([^\"]+)\"").Groups[1].Value; if (!Safe(u)) u = ""; if (u != "" && !u.EndsWith("/")) u += "/"; bool tell = u != "" && key != ""; string ask = u + "ping?v=" + Uri.EscapeDataString(ver) + "&s=";
		try
		{
			do { if (tell && Ping(ask + "game", key) == 401) tell = false; } while (!game.WaitForExit(45000)); string note = string.Format("{0:X}|{1}|{2}|{3:s}", game.ExitCode, (int)(DateTime.UtcNow - t0).TotalSeconds, ver, DateTime.Now), d = Path.Combine(root, "NexusUE\\Saved"); Directory.CreateDirectory(d); File.WriteAllText(Path.Combine(d, "last_exit.txt"), note);
		}
		catch (Exception) { } if (tell) Ping(ask + "off", key);
	}
	static int Run(string[] a)
	{
		string root = Path.GetDirectoryName(Assembly.GetExecutingAssembly().Location), bin = Path.Combine(root, "NexusUE\\Binaries\\Win64"), fast = Path.Combine(bin, "NexusUE-Win64-Shipping.exe"), log = Path.Combine(bin, "NexusUE.exe");
		bool wantLog = a.Length > 0 && a[0].TrimStart('-', '/').Equals("log", StringComparison.OrdinalIgnoreCase); string exe = wantLog || !File.Exists(fast) ? log : fast;
		try
		{

			foreach (string n in new string[] { "NexusUE-Win64-Shipping", "NexusUE" }) foreach (Process p in Process.GetProcessesByName(n))
			{
				string f = ""; try { f = p.MainModule.FileName; } catch (Exception) { }
				if (!f.StartsWith(bin, StringComparison.OrdinalIgnoreCase)) continue;
				for (int w = 0; w < 100 && !p.HasExited && p.MainWindowHandle == IntPtr.Zero; ++w) { System.Threading.Thread.Sleep(200); p.Refresh(); }
				if (!p.HasExited) { ShowWindow(p.MainWindowHandle, 9); SetForegroundWindow(p.MainWindowHandle); return 0; }
			}
			if (!File.Exists(exe)) throw new Exception("The game is not in " + bin + ".\r\nPlease install it again; saves and settings stay.");
			StringBuilder s = new StringBuilder("-NotInstalled"); for (int i = wantLog ? 1 : 0; i < a.Length; ++i) s.Append(' ').Append(a[i].IndexOf(' ') < 0 ? a[i] : "\"" + a[i] + "\"");
			ProcessStartInfo go = new ProcessStartInfo(exe, s.ToString()) { WorkingDirectory = bin, UseShellExecute = false }; string net, pass; if (Pass(root, out net, out pass)) { go.EnvironmentVariables["RDSE_ONLINE"] = net; go.EnvironmentVariables["RDSE_TICKET"] = pass; } else { go.EnvironmentVariables.Remove("RDSE_ONLINE"); go.EnvironmentVariables.Remove("RDSE_TICKET"); }
			game = Process.Start(go); return 0;
		}
		catch (Exception e) { MessageBox.Show(e.Message, "Demons Souls in Unreal", MessageBoxButtons.OK, MessageBoxIcon.Error); return 1; }
	}
}
