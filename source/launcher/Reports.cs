using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net;
using System.Text;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;
using IOPath = System.IO.Path;

namespace DsPack
{
	class Fall { public string Code = "", Ver = "", Mark = "", Detail = ""; public DateTime When; public int Minutes; }

	static class Reports
	{
		public const int Most = 11 << 20;
		static HttpWebRequest Ask(string url, string token, string how, int wait)
		{
			ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12; HttpWebRequest r = (HttpWebRequest)WebRequest.Create(url); r.UserAgent = DsHome.Engine; r.AllowAutoRedirect = false; r.Method = how; r.Timeout = r.ReadWriteTimeout = wait; if (!string.IsNullOrEmpty(token)) r.Headers["Authorization"] = "Bearer " + token; return r;
		}
		static int Take(HttpWebRequest r, out string text)
		{
			text = ""; try { using (HttpWebResponse a = (HttpWebResponse)r.GetResponse()) using (StreamReader s = new StreamReader(a.GetResponseStream(), Encoding.UTF8)) { text = s.ReadToEnd(); return (int)a.StatusCode; } }
			catch (WebException e) { HttpWebResponse a = e.Response as HttpWebResponse; if (a == null) return 0; using (a) return (int)a.StatusCode; } catch (Exception) { return 0; }
		}
		static string Base(string file) { return DsHome.Net(file); }
		public static int Ping(string token, string state, string ver) { string b = Base("update.txt"), t; if (b == "" || string.IsNullOrEmpty(token)) return 0; try { return Take(Ask(b + "ping?s=" + state + "&v=" + Uri.EscapeDataString(ver ?? ""), token, "GET", 15000), out t); } catch (Exception) { return 0; } }
		static string Cut(string s, int n) { s = s ?? ""; return s.Length <= n ? s : s.Substring(0, n); }
		public static bool Banned(Exception ex) { try { WebException e = ex as WebException; HttpWebResponse a = e == null ? null : e.Response as HttpWebResponse; if (a == null || (int)a.StatusCode != 403) return false; using (StreamReader r = new StreamReader(a.GetResponseStream())) return r.ReadToEnd().Contains("\"banned\""); } catch (Exception) { return false; } }
		public static int Send(string token, string kind, string text, string detail, string ver, out string id)
		{
			id = ""; string b = Base("auth.txt"), t; if (b == "") return 0;
			try
			{
				byte[] d = Encoding.UTF8.GetBytes(new JavaScriptSerializer().Serialize(new Dictionary<string, object> { { "kind", kind }, { "text", Cut(text, 4000) }, { "detail", Cut(Names(detail), 3000) }, { "ver", ver } })); HttpWebRequest r = Ask(b + "report", token, "POST", 25000); r.ContentType = "application/json"; r.ContentLength = d.Length; using (Stream s = r.GetRequestStream()) s.Write(d, 0, d.Length);
				int c = Take(r, out t); if (c == 200) id = Convert.ToString(((Dictionary<string, object>)new JavaScriptSerializer().DeserializeObject(t))["id"]); return c;
			}
			catch (Exception) { return 0; }
		}
		public static int Logs(string token, string id, string zip)
		{
			try { string t; HttpWebRequest r = Ask(Base("auth.txt") + "report/" + id, token, "POST", 300000); r.ContentType = "application/zip"; r.AllowWriteStreamBuffering = false; using (FileStream f = File.OpenRead(zip)) { r.ContentLength = f.Length; using (Stream s = r.GetRequestStream()) f.CopyTo(s); } return Take(r, out t); } catch (Exception) { return 0; }
		}
		public static string Names(string s)
		{
			if (string.IsNullOrEmpty(s)) return s ?? ""; string home = Environment.GetFolderPath(Environment.SpecialFolder.UserProfile);
			foreach (string h in new[] { home, home.Replace('\\', '/'), home.Replace("\\", "\\\\") }) if (h.Length > 3) s = Regex.Replace(s, Regex.Escape(h), "%USERPROFILE%", RegexOptions.IgnoreCase);
			s = Regex.Replace(s, "<(MachineId|EpicAccountId|LoginId|UserName|ComputerName|UserActivityHint|UserDescription)>[^<]*</\\1>", "<$1></$1>"); s = Regex.Replace(s, "\\b(Computer|User|LoginId|EpicAccountId|MachineId)[ \\t]*[:=][ \\t]*[^\\r\\n,\"<|]+", "$1: -");
			foreach (string n in new[] { Environment.MachineName, Environment.UserName, IOPath.GetFileName(home) }) if (!string.IsNullOrEmpty(n) && n.Length >= 3) s = Regex.Replace(s, "(?<![\\p{L}\\p{N}])" + Regex.Escape(n) + "(?![\\p{L}\\p{N}])", "-", RegexOptions.IgnoreCase); return s;
		}
		static string Tail(string f, long most)
		{
			using (FileStream s = new FileStream(f, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete)) { bool cut = s.Length > most; if (cut) s.Seek(-most, SeekOrigin.End); using (StreamReader r = new StreamReader(s, Encoding.UTF8, true)) return (cut ? "...\r\n" : "") + r.ReadToEnd(); }
		}
		static readonly string[] Kinds = { ".log", ".txt", ".json", ".ini", ".xml", ".runtime-xml" };
		static IEnumerable<FileInfo> Newest(string dir, int n) { try { return !Directory.Exists(dir) ? new FileInfo[0] : new DirectoryInfo(dir).GetFiles("*", SearchOption.AllDirectories).Where(f => Kinds.Contains(f.Extension.ToLowerInvariant())).OrderByDescending(f => f.LastWriteTimeUtc).Take(n).ToArray(); } catch (Exception) { return new FileInfo[0]; } }
		public static int Pack(string to, string zip, string about)
		{
			int n = 0; for (long part = 4 << 20; part >= 1 << 18; part /= 4)
			{
				if (File.Exists(zip)) File.Delete(zip); n = 0;
				using (ZipArchive z = ZipFile.Open(zip, ZipArchiveMode.Create))
				{
					Action<string, string> put = (name, text) => { ZipArchiveEntry e = z.CreateEntry(name, CompressionLevel.Optimal); using (StreamWriter w = new StreamWriter(e.Open(), new UTF8Encoding(false))) w.Write(Names(text)); ++n; }; Action<string, string> add = (f, name) => { try { if (File.Exists(f)) put(name, Tail(f, part)); } catch (Exception) { } };
					string saved = IOPath.Combine(to, "NexusUE", "Saved"), ds = IOPath.Combine(to, "NexusUE", "Content", "Ds"), logs = IOPath.Combine(saved, "Logs"), falls = IOPath.Combine(saved, "Crashes"), work = IOPath.Combine(ds, "_work", "_log"); put("machine.txt", about);
					foreach (FileInfo f in Newest(logs, 4)) add(f.FullName, "Logs/" + f.Name); foreach (FileInfo f in Newest(falls, 6)) add(f.FullName, "Crashes/" + f.Directory.Name + "/" + f.Name); foreach (FileInfo f in Newest(work, 40)) add(f.FullName, "converter/" + f.Name);
					add(IOPath.Combine(saved, "Config", "Windows", "GameUserSettings.ini"), "GameUserSettings.ini"); add(IOPath.Combine(saved, "last_exit.txt"), "last_exit.txt"); add(IOPath.Combine(saved, "framegen.txt"), "framegen.txt"); add(IOPath.Combine(to, "converter_report.txt"), "converter_report.txt"); add(IOPath.Combine(ds, "data_report.json"), "data_report.json"); add(IOPath.Combine(ds, "settings.ini"), "settings.ini");
				}
				if (new FileInfo(zip).Length <= Most) return n;
			}
			return n;
		}
		static string Note(string to) { return IOPath.Combine(to, "NexusUE", "Saved", "last_exit.txt"); }
		static readonly string[] Fine = { "0", "40010004", "C000013A", "C0000142" };
		public static Fall Last(string to)
		{
			try
			{
				string f = Note(to); if (!File.Exists(f)) return null; string raw = File.ReadAllText(f); if (File.Exists(f + ".seen") && File.ReadAllText(f + ".seen") == raw) return null; string[] p = raw.Trim().Split('|'); if (p.Length < 4 || Fine.Contains(p[0])) return null;
				Fall x = new Fall { Code = p[0], Minutes = int.Parse(p[1]) / 60, Ver = p[2], Mark = raw, When = DateTime.ParseExact(p[3], "s", CultureInfo.InvariantCulture) }; DateTime from = x.When.AddSeconds(-60 - int.Parse(p[1])); StringBuilder s = new StringBuilder("The game ended with code " + x.Code + " after " + (int.Parse(p[1]) / 60) + " min " + (int.Parse(p[1]) % 60) + " s, " + x.When.ToString("yyyy-MM-dd HH:mm") + ".\n");
				foreach (FileInfo c in Newest(IOPath.Combine(to, "NexusUE", "Saved", "Crashes"), 12).Where(c => c.Extension == ".runtime-xml" && c.LastWriteTime > from && c.LastWriteTime < x.When.AddMinutes(2)).Take(1)) { string t = Tail(c.FullName, 1 << 20); foreach (string k in new[] { "CrashType", "ErrorMessage", "PCallStack" }) { Match m = Regex.Match(t, "<" + k + ">([^<]*)</" + k + ">"); if (m.Success && m.Groups[1].Value.Trim() != "") s.Append(Cut(Regex.Replace(WebUtility.HtmlDecode(m.Groups[1].Value.Trim()), "[ \\t]{2,}|0x[0-9a-fA-F]{12,16} \\+ ", " "), 1500) + "\n"); } }
				s.Append(Windows(from)); x.Detail = Names(s.ToString()).Trim(); return x;
			}
			catch (Exception) { return null; }
		}
		static string Windows(DateTime from)
		{
			try
			{
				using (EventLog l = new EventLog("Application")) for (int i = l.Entries.Count - 1, k = 0; i >= 0 && k < 1500; --i, ++k)
				{
					EventLogEntry e = l.Entries[i]; if (e.TimeGenerated < from) break; if (e.Source != "Application Error" || e.Message.IndexOf("NexusUE", StringComparison.OrdinalIgnoreCase) < 0) continue; return Cut(Regex.Replace(e.Message, "\\r?\\n.*(?:path|Report Id|package).*", "", RegexOptions.IgnoreCase).Trim(), 900) + "\n";
				}
			}
			catch (Exception) { } return "";
		}
		public static void Seen(string to, Fall x) { try { File.WriteAllText(Note(to) + ".seen", x.Mark); } catch (Exception) { } }
	}
}
