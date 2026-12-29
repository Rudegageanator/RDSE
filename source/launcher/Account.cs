using System;
using System.Collections.Generic;
using System.IO;
using System.Net;
using System.Web.Script.Serialization;

namespace DsPack
{

	static class AuthClient
	{
		public static string Base()
		{
			return DsHome.Net("auth.txt");
		}
		public static int Post(string path, Dictionary<string, object> body, string token, out Dictionary<string, object> back)
		{
			string b = Base(); if (b == "") { back = new Dictionary<string, object>(); return 0; } return Send(b + path, body, "Authorization", string.IsNullOrEmpty(token) ? "" : "Bearer " + token, 20000, out back);
		}
		public static int Send(string url, Dictionary<string, object> body, string head, string value, int ms, out Dictionary<string, object> back, Action<HttpWebRequest> made = null)
		{
			back = new Dictionary<string, object>(); string t = ""; int c = 0; if (!DsHome.Safe(url)) return 0;
			try
			{
				ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12; HttpWebRequest r = (HttpWebRequest)WebRequest.Create(url); r.UserAgent = "RDSE"; r.AllowAutoRedirect = false; r.Timeout = r.ReadWriteTimeout = ms; if (value != "") r.Headers[head] = value; if (made != null) made(r);
				if (body != null) { byte[] d = System.Text.Encoding.UTF8.GetBytes(new JavaScriptSerializer().Serialize(body)); r.Method = "POST"; r.ContentType = "application/json"; r.ContentLength = d.Length; using (Stream s = r.GetRequestStream()) s.Write(d, 0, d.Length); }
				HttpWebResponse a; try { a = (HttpWebResponse)r.GetResponse(); } catch (WebException e) { a = e.Response as HttpWebResponse; if (a == null) return 0; }
				using (a) using (StreamReader s = new StreamReader(a.GetResponseStream(), System.Text.Encoding.UTF8)) { c = (int)a.StatusCode; t = s.ReadToEnd(); }
			}
			catch (Exception) { return 0; }
			try { back = (Dictionary<string, object>)new JavaScriptSerializer { MaxJsonLength = 16 << 20 }.DeserializeObject(t) ?? back; } catch (Exception) { if (c == 200) return 0; } return c;
		}
		public static string Get(Dictionary<string, object> o, string k) { object v; return o != null && o.TryGetValue(k, out v) && v != null ? Convert.ToString(v) : ""; }
		public static string Why(int c, Dictionary<string, object> o)
		{
			string e = Get(o, "error");
			switch (e)
			{
				case "taken": return "Somebody already has this name. Please choose another one.";
				case "name": return "A name has 3 to 20 letters, numbers, spaces or _ . - and starts and ends with a letter or number.";
				case "password": return "This password is too easy. Use at least 8 characters, and not your name.";
				case "code": return "That code is not right. Use the newest one from your phone.";
				case "expired": return "This took too long. Please start again.";
				case "wrong": return "Name, password or code is not right. Every code works only once; wait for the next one.";
				case "wait": return "Too many wrong tries. Please wait 15 minutes.";
				case "banned": return "This account or connection is banned.";
				case "invalid key": return "That key was not accepted. If your account already has a password, sign in with it.";
				case "sign in": return "Please sign in again.";
			}
			return c == 0 ? "Could not reach the sign-in server." : c == 429 ? "Too many tries. Please wait a moment." : c == 404 || c == 410 ? "The server and this launcher do not fit together. Please update." : "The server did not take it (" + c + ").";
		}
	}

	class Hero
	{
		public string Name { get; set; }
		public string Cls { get; set; }
		public int Level { get; set; }
		public long Souls { get; set; }
		public string Icon { get; set; }
		public string SaveHash { get; set; }
		public string Slot { get; set; }
		[ScriptIgnore] public bool Has;
		[ScriptIgnore] public string Place = "", When = "", Map = "";
		[ScriptIgnore] public int Nr = -1, Cycle;
		[ScriptIgnore] public int[] Stat = new int[0];
		[ScriptIgnore] public bool Soul;
		public Hero() { Name = "New character"; Cls = ""; Level = 0; Souls = 0; Icon = ""; SaveHash = ""; Slot = ""; }
	}

	class Account
	{
		public string Id { get; set; }
		public string Name { get; set; }
		public int Level { get; set; }
		public bool Online { get; set; }
		public int Sel { get; set; }
		public List<Hero> Heroes { get; set; }
		public string Token { get; set; }

		public Account() { Id = ""; Name = "Slayer of Demons"; Level = 1; Online = true; Sel = 0; Heroes = new List<Hero>(); Token = ""; }

		static string Where(string install) { return System.IO.Path.Combine(install, "account.json"); }

		public static Account Load(string install)
		{
			Account a = null; bool fresh = false;
			try { string p = Where(install); if (File.Exists(p)) a = new JavaScriptSerializer().Deserialize<Account>(File.ReadAllText(p)); }
			catch (Exception) { }
			if (a == null) { a = new Account(); fresh = true; }
			if (string.IsNullOrEmpty(a.Id)) a.Id = Guid.NewGuid().ToString("N");
			if (a.Heroes == null) a.Heroes = new List<Hero>();
			if (a.Heroes.Count == 0) a.Heroes.Add(new Hero());
			if (a.Sel < 0 || a.Sel >= a.Heroes.Count) a.Sel = 0;
			if (fresh) { try { string u = Environment.UserName; if (!string.IsNullOrEmpty(u)) a.Name = u; } catch (Exception) { } a.Save(install); }
			return a;
		}

		public void Save(string install)
		{
			try { File.WriteAllText(Where(install), new JavaScriptSerializer().Serialize(this)); } catch (Exception) { }
		}

		public Hero Current { get { return Heroes != null && Sel >= 0 && Sel < Heroes.Count ? Heroes[Sel] : null; } }
	}
}
