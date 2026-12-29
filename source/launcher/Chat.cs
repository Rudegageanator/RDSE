using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Net;
using System.Threading;
using System.Windows;
using System.Windows.Automation;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Shapes;
using System.Windows.Threading;
using WpfPath = System.Windows.Shapes.Path;

namespace DsPack
{
	static class Jot
	{
		public static string S(Dictionary<string, object> d, string k) { object v; return d != null && d.TryGetValue(k, out v) && v != null ? Convert.ToString(v, System.Globalization.CultureInfo.InvariantCulture) : ""; }
		public static long N(Dictionary<string, object> d, string k) { try { object v; return d != null && d.TryGetValue(k, out v) && v != null ? Convert.ToInt64(v) : 0; } catch (Exception) { return 0; } }
		public static bool B(Dictionary<string, object> d, string k) { object v; return d != null && d.TryGetValue(k, out v) && v is bool && (bool)v; }
		public static Dictionary<string, object> D(Dictionary<string, object> d, string k) { object v; return d != null && d.TryGetValue(k, out v) ? v as Dictionary<string, object> ?? new Dictionary<string, object>() : new Dictionary<string, object>(); }
		public static List<Dictionary<string, object>> L(Dictionary<string, object> d, string k) { object v; object[] a = d != null && d.TryGetValue(k, out v) ? v as object[] : null; return a == null ? new List<Dictionary<string, object>>() : a.OfType<Dictionary<string, object>>().ToList(); }
	}

	class ChatLine
	{
		readonly string net, sid = Guid.NewGuid().ToString("N").Substring(0, 16); readonly Dispatcher ui; readonly Func<string> token; readonly object gate = new object(); readonly AutoResetEvent nudge = new AutoResetEvent(false);
		volatile string ticket = ""; volatile bool gone, inside; volatile HttpWebRequest hangs; string of = ""; Dictionary<string, object> face; bool play; string state = "";
		public Action<string> State; public Action<Dictionary<string, object>> In, Event;
		public ChatLine(string root, Dispatcher d, Func<string> t)
		{
			ui = d; token = t; string u = ""; try { string f = System.IO.Path.Combine(root, "online.txt"); if (File.Exists(f)) u = File.ReadAllText(f).Trim().TrimEnd('/'); } catch (Exception) { }
			net = DsHome.Safe(u) ? u : "https://online.rudeengines.app"; try { ServicePointManager.FindServicePoint(new Uri(net)).ConnectionLimit = 12; } catch (Exception) { }
		}
		public void Start() { Thread t = new Thread(Run) { IsBackground = true }; t.Start(); }
		public void Stop() { gone = true; nudge.Set(); string t = ticket; if (inside && t != "") { Dictionary<string, object> o; Say_("/chat/bye", new Dictionary<string, object>(), t, 1500, out o); } }
		public void Nudge() { if (token() == of && !gone) { nudge.Set(); return; } if (token() == "") Tell("out"); HttpWebRequest r = hangs; if (r != null) try { r.Abort(); } catch (Exception) { } nudge.Set(); }
		void Tell(string s) { if (s == state) return; state = s; ui.BeginInvoke((Action)delegate { if (State != null) State(s); }); }
		int Say_(string path, Dictionary<string, object> b, string t, int ms, out Dictionary<string, object> o, Action<HttpWebRequest> made = null) { b["sid"] = sid; b["c"] = 1; return AuthClient.Send(net + path, b, "X-Ticket", t, ms, out o, made); }
		public void Wear(Dictionary<string, object> f, bool p)
		{
			lock (gate) { face = f; play = p; } if (!inside) return; Dictionary<string, object> b = new Dictionary<string, object> { { "play", p } }; if (f != null) b["face"] = f; Ask("/chat/face", b, null);
		}
		public void Ask(string path, Dictionary<string, object> b, Action<int, Dictionary<string, object>> then)
		{
			string t = ticket; ThreadPool.QueueUserWorkItem(delegate { Dictionary<string, object> o; int c = Say_(path, b, t, 15000, out o); if (then != null) ui.BeginInvoke((Action)delegate { then(c, o); }); });
		}
		void Rest(double s) { nudge.WaitOne(TimeSpan.FromSeconds(s)); }
		void Run()
		{
			int bad = 0;
			while (!gone)
			{
				string k = token(); if (k != of) { of = k; ticket = ""; inside = false; } if (k == "") { Tell("out"); Rest(2); continue; } Dictionary<string, object> o; int c;
				if (ticket == "")
				{
					c = AuthClient.Send(net + "/ticket", new Dictionary<string, object>(), "Authorization", "Bearer " + k, 15000, out o); string t = Jot.S(o, "ticket"); if (c == 200 && t != "") { ticket = t; bad = 0; continue; }
					Tell(c == 401 ? "out" : c == 403 ? "banned" : "away"); Rest(c == 401 ? 20 : Math.Min(60, 5 * ++bad)); continue;
				}
				if (!inside)
				{
					Dictionary<string, object> b = new Dictionary<string, object>(); lock (gate) { b["play"] = play; if (face != null) b["face"] = face; } c = Say_("/chat/in", b, ticket, 15000, out o);
					if (c == 200 && Jot.S(o, "id") != "") { inside = true; bad = 0; state = "in"; Dictionary<string, object> q = o; ui.BeginInvoke((Action)delegate { if (In != null) In(q); }); continue; }
					if (c == 401) ticket = ""; Tell(c == 403 ? "banned" : c == 426 ? "old" : c == 401 ? state : "away"); Rest(c == 401 ? 1 : c == 403 ? 60 : Math.Min(60, 5 * ++bad)); continue;
				}
				c = Say_("/chat/wait", new Dictionary<string, object>(), ticket, 45000, out o, r => hangs = r); hangs = null; if (gone) return; if (token() != of) continue;
				if (c == 200 && Jot.S(o, "error") == "") { bad = 0; List<Dictionary<string, object>> L = Jot.L(o, "events"); if (L.Count > 0) { ui.BeginInvoke((Action)delegate { if (Event != null) foreach (Dictionary<string, object> e in L) Event(e); }); Thread.Sleep(250); } continue; }
				inside = false; if (c == 401) ticket = ""; if (c != 200 && c != 401) { Tell(c == 403 ? "banned" : "away"); Rest(Math.Min(60, 3 * ++bad)); }
			}
		}
	}

	class Msg
	{
		public long Id, T; public string Who, Name, Say;
		public static Msg Of(Dictionary<string, object> d) { return new Msg { Id = Jot.N(d, "id"), T = Jot.N(d, "t"), Who = Jot.S(d, "who"), Name = Jot.S(d, "name"), Say = Jot.S(d, "say") }; }
		public DateTime When { get { return new DateTime(1970, 1, 1, 0, 0, 0, DateTimeKind.Utc).AddSeconds(T).ToLocalTime(); } }
		public string Clock_ { get { DateTime w = When, n = DateTime.Now; return w.Date == n.Date ? w.ToString("HH:mm") : w.Date == n.Date.AddDays(-1) ? "Yesterday " + w.ToString("HH:mm") : w.ToString("d MMM HH:mm", System.Globalization.CultureInfo.InvariantCulture); } }
	}

	class Says : Grid
	{
		static readonly uint[] Tints = { 0x5BE7EF, 0x8FD18A, 0xE9A36B, 0xB9A2F2, 0xF08FA8, 0x7FB6F5, 0xE4CF74, 0x6FD9B4 };
		readonly StackPanel list = new StackPanel { Margin = new Thickness(14, 10, 8, 10) }; readonly ScrollViewer sv; readonly Plate down, older; readonly bool two; readonly List<Msg> all = new List<Msg>(); readonly Dictionary<long, FrameworkElement> rows = new Dictionary<long, FrameworkElement>(); readonly TextBlock first;
		public string Me = ""; public Action<string> Name_; public Action<Msg> Flag; public Action<long> Older; bool more;
		public Says(bool alone, string hello)
		{
			two = alone; sv = new ScrollViewer { Content = list, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Focusable = false }; Children.Add(sv); first = Paint.T(hello, 12, Paint.Dim); first.LineHeight = 17; first.Margin = new Thickness(0, 0, 6, 8);
			older = Small("Show earlier messages"); older.HorizontalAlignment = HorizontalAlignment.Center; older.Margin = new Thickness(0, 0, 0, 8); older.Click += delegate { if (Older != null && all.Count > 0) { older.IsEnabled = false; Older(all[0].Id); } };
			down = Small("New messages"); down.HorizontalAlignment = HorizontalAlignment.Center; down.VerticalAlignment = VerticalAlignment.Bottom; down.Margin = new Thickness(0, 0, 0, 8); down.Visibility = Visibility.Collapsed; down.Rest = Paint.B(0x12505C); down.Click += delegate { sv.ScrollToEnd(); }; Children.Add(down);
			sv.ScrollChanged += delegate { if (Low()) down.Visibility = Visibility.Collapsed; };
		}
		public static Plate Small(string s) { Plate p = new Plate { Height = 26 }; TextBlock t = Paint.T(s, 12, Paint.Text); t.VerticalAlignment = VerticalAlignment.Center; t.Margin = new Thickness(12, 0, 12, 0); p.Face.Child = t; p.Face.CornerRadius = new CornerRadius(13); AutomationProperties.SetName(p, s); return p; }
		public static Brush Tint(string id) { int h = 0; foreach (char c in id) h = (h * 31 + c) & 0xFFFFFF; return Paint.B(Tints[h % Tints.Length]); }
		public Msg End { get { return all[all.Count - 1]; } }
		public long Last { get { return all.Count == 0 ? 0 : all[all.Count - 1].Id; } }
		bool Low() { return sv.VerticalOffset >= sv.ScrollableHeight - 24; }
		public void Fill(List<Msg> L, bool most) { all.Clear(); all.AddRange(L); more = most; Draw(); sv.UpdateLayout(); sv.ScrollToEnd(); down.Visibility = Visibility.Collapsed; }
		public void Before(List<Msg> L, bool most) { double was = sv.ScrollableHeight, at = sv.VerticalOffset; all.InsertRange(0, L); more = most; older.IsEnabled = true; Draw(); sv.UpdateLayout(); sv.ScrollToVerticalOffset(at + sv.ScrollableHeight - was); }
		public void Add(Msg m) { if (rows.ContainsKey(m.Id)) return; bool low = Low() || m.Who == Me; all.Add(m); if (all.Count > 400) { all.RemoveRange(0, 100); more = true; Draw(); } else Row(m, all.Count > 1 ? all[all.Count - 2] : null); if (low) { sv.UpdateLayout(); sv.ScrollToEnd(); } else down.Visibility = Visibility.Visible; }
		public void Cut(long id) { if (all.RemoveAll(m => m.Id == id) > 0) Draw(); }
		public void Cut(string who) { if (all.RemoveAll(m => m.Who == who) > 0) Draw(); }
		void Draw() { list.Children.Clear(); rows.Clear(); if (more) list.Children.Add(older); else list.Children.Add(first); for (int i = 0; i < all.Count; ++i) Row(all[i], i > 0 ? all[i - 1] : null); }
		void Row(Msg m, Msg was)
		{
			bool mine = m.Who == Me, same = was != null && was.Who == m.Who && m.T - was.T < 180; StackPanel p = new StackPanel { Margin = new Thickness(0, same ? 2 : 10, 0, 0), Background = Brushes.Transparent };
			if (was == null || was.When.Date != m.When.Date) { DateTime d = m.When.Date; string s = d == DateTime.Today ? "Today" : d == DateTime.Today.AddDays(-1) ? "Yesterday" : d.ToString("d MMMM", System.Globalization.CultureInfo.InvariantCulture); TextBlock t = Paint.T(s, 11, Paint.Dim, true); t.HorizontalAlignment = HorizontalAlignment.Center; t.Margin = new Thickness(0, 4, 0, 6); p.Children.Add(t); }
			if (!same)
			{
				DockPanel h = new DockPanel { LastChildFill = false }; TextBlock at = Paint.T(m.When.ToString("HH:mm"), 10.5, Paint.Dim); at.VerticalAlignment = VerticalAlignment.Center; at.Margin = new Thickness(6, 1, 6, 0);
				if (!two) { Plate n = new Plate { Rest = Brushes.Transparent, Over = Paint.A(0.1, 0xFFFFFF), Edge = Brushes.Transparent }; TextBlock t = Paint.T(m.Name, 13.5, mine ? Paint.Gold : Tint(m.Who), true); t.TextWrapping = TextWrapping.NoWrap; t.TextTrimming = TextTrimming.CharacterEllipsis; t.MaxWidth = 210; n.Face.Child = t; n.Face.Padding = new Thickness(4, 0, 4, 1); n.Margin = new Thickness(-5, 0, 0, 0); n.ToolTip = "Show profile"; AutomationProperties.SetName(n, "Profile of " + m.Name); string who = m.Who; n.Click += delegate { if (Name_ != null) Name_(who); }; h.Children.Add(n); }
				else if (mine) DockPanel.SetDock(at, Dock.Right); h.Children.Add(at); p.Children.Add(h);
			}
			Grid g = new Grid(); TextBlock say = Paint.T(m.Say, 13.5, Paint.Text); say.LineHeight = 19; Plate flag = null; Grid hide = null;
			if (!mine) { flag = new Plate { Width = 22, Height = 20, Rest = Brushes.Transparent, Over = Paint.A(0.12, 0xFFFFFF), Edge = Brushes.Transparent, ToolTip = "Report this message" }; flag.Face.Child = new WpfPath { Data = Geometry.Parse("M2,12 L2,1 L10,1 L8,4 L10,7 L2,7"), Stroke = Paint.Coral, StrokeThickness = 1.2, Width = 9, Height = 11, Stretch = Stretch.Uniform, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center }; AutomationProperties.SetName(flag, "Report this message"); Msg q = m; flag.Click += delegate { if (Flag != null) Flag(q); }; hide = new Grid { Opacity = 0, HorizontalAlignment = two ? HorizontalAlignment.Left : HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Top }; hide.Children.Add(flag); }
			if (two)
			{
				Border b = new Border { CornerRadius = new CornerRadius(9), Padding = new Thickness(11, 6, 11, 7), MaxWidth = 246, HorizontalAlignment = mine ? HorizontalAlignment.Right : HorizontalAlignment.Left, Background = mine ? (Brush)Paint.VGrad(0x135663, 0x0F4450) : Paint.A(0.85, 0x13262F), BorderBrush = mine ? Paint.A(0.6, 0x1FB6C8) : Paint.A(0.6, 0x1F4A54), BorderThickness = new Thickness(1), Margin = new Thickness(0, 0, 6, 0), Child = say }; g.Children.Add(b); if (flag != null) { b.SizeChanged += delegate { hide.Margin = new Thickness(b.ActualWidth + 4, 5, 0, 0); }; g.Children.Add(hide); }
			}
			else { say.Margin = new Thickness(0, 0, 24, 0); g.Children.Add(say); if (flag != null) g.Children.Add(hide); }
			p.Children.Add(g); if (flag != null) { p.MouseEnter += delegate { hide.Opacity = 1; }; p.MouseLeave += delegate { if (!flag.IsKeyboardFocused) hide.Opacity = 0; }; flag.GotKeyboardFocus += delegate { hide.Opacity = 1; }; flag.LostKeyboardFocus += delegate { hide.Opacity = 0; }; }
			rows[m.Id] = p; list.Children.Add(p);
		}
	}

	class Entry : StackPanel
	{
		readonly TextBox box; readonly TextBlock note = Paint.T("", 12.5, Paint.Gold), left = Paint.T("", 11, Paint.Dim), hint; readonly Plate go; readonly WrapPanel ask = new WrapPanel { Margin = new Thickness(0, 2, 0, 12) }; readonly DispatcherTimer calm = new DispatcherTimer(); public Action<string, Action<bool>> Send; bool busy;
		public Entry(string empty, int most)
		{
			Margin = new Thickness(14, 0, 14, 14); note.Margin = new Thickness(0, 0, 0, 6); note.LineHeight = 17; note.Visibility = Visibility.Collapsed; ask.Visibility = Visibility.Collapsed; Children.Add(note); Children.Add(ask); Grid g = new Grid(); g.ColumnDefinitions.Add(new ColumnDefinition()); g.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); Children.Add(g);
			box = new TextBox { Background = Brushes.Transparent, Foreground = Paint.Text, CaretBrush = Paint.Text, BorderThickness = new Thickness(0), FontSize = 13.5, MaxLength = most, TextWrapping = TextWrapping.Wrap, MaxHeight = 82, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, VerticalContentAlignment = VerticalAlignment.Center, Margin = new Thickness(10, 8, 8, 8) }; AutomationProperties.SetName(box, empty); hint = Paint.T(empty, 13.5, Paint.Dim); hint.IsHitTestVisible = false; hint.VerticalAlignment = VerticalAlignment.Center; hint.Margin = new Thickness(13, 0, 0, 0); hint.TextWrapping = TextWrapping.NoWrap; hint.TextTrimming = TextTrimming.CharacterEllipsis;
			Grid q = new Grid(); q.Children.Add(box); q.Children.Add(hint); Border b = new Border { CornerRadius = new CornerRadius(4), Background = Paint.VGrad(0x0E2630, 0x0A1E27), BorderBrush = Paint.Line, BorderThickness = new Thickness(1), MinHeight = 40, Child = q }; g.Children.Add(b); box.GotKeyboardFocus += delegate { b.BorderBrush = Paint.Teal; }; box.LostKeyboardFocus += delegate { b.BorderBrush = Paint.Line; };
			go = new Plate { Width = 42, Height = 40, Margin = new Thickness(8, 0, 0, 0), VerticalAlignment = VerticalAlignment.Bottom, Rest = Paint.VGrad(0x135663, 0x0F4450), Over = Paint.VGrad(0x1C7484, 0x155C69), Edge = Paint.Teal, ToolTip = "Send" }; go.Face.CornerRadius = new CornerRadius(4); go.Face.Child = new WpfPath { Data = Geometry.Parse("M1,8 L15,1 L10,15 L7.5,9 Z M7.5,9 L15,1"), Stroke = Paint.TealUp, StrokeThickness = 1.3, StrokeLineJoin = PenLineJoin.Round, Width = 16, Height = 16, Stretch = Stretch.Uniform, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center }; AutomationProperties.SetName(go, "Send"); Grid.SetColumn(go, 1); g.Children.Add(go);
			left.HorizontalAlignment = HorizontalAlignment.Right; left.Visibility = Visibility.Collapsed; Children.Add(left); box.TextChanged += delegate { hint.Visibility = box.Text == "" ? Visibility.Visible : Visibility.Collapsed; int n = most - box.Text.Length; left.Text = n + " left"; left.Visibility = n < 60 ? Visibility.Visible : Visibility.Collapsed; };
			go.Click += delegate { Off(); }; box.PreviewKeyDown += delegate (object s, KeyEventArgs e) { if (e.Key == Key.Enter) { e.Handled = true; Off(); } }; calm.Tick += delegate { calm.Stop(); note.Visibility = Visibility.Collapsed; };
		}
		void Off() { string t = box.Text.Trim(); if (t == "" || busy || Send == null) return; busy = true; go.IsEnabled = false; Send(t, delegate (bool ok) { busy = false; go.IsEnabled = true; if (ok) { box.Text = ""; if (note.Foreground != Paint.Teal) note.Visibility = Visibility.Collapsed; } box.Focus(); }); }
		public void Say(string s, Brush c, double sec) { note.Text = s; note.Foreground = c; note.Visibility = s == "" ? Visibility.Collapsed : Visibility.Visible; calm.Stop(); if (sec > 0) { calm.Interval = TimeSpan.FromSeconds(sec); calm.Start(); } }
		public void Question(string s, string yes, Action then)
		{
			Say(s, Paint.Gold, 0); ask.Children.Clear(); Plate a = Says.Small(yes), b = Says.Small("Cancel"); a.Edge = Paint.Coral; a.Margin = new Thickness(0, 0, 8, 0); Action end = delegate { ask.Visibility = Visibility.Collapsed; note.Visibility = Visibility.Collapsed; }; a.Click += delegate { end(); then(); }; b.Click += delegate { end(); }; ask.Children.Add(a); ask.Children.Add(b); ask.Visibility = Visibility.Visible; a.Focus();
		}
		public void Type(string s) { box.Text = s; Off(); }
		public void Take() { box.Focus(); }
	}

	class Social : Grid
	{
		public const double Wide = 340; static readonly string[] Names = { "Server Social", "Friends", "Private Chats" }, Stat = { "Vitality", "Intelligence", "Endurance", "Strength", "Dexterity", "Magic", "Faith", "Luck" };
		readonly ChatLine line; readonly FontFamily serif; readonly Func<int, string> cls; readonly Func<int, ImageSource> pic; readonly Func<string, string> where; readonly Plate[] tabs = new Plate[3]; readonly TextBlock[] marks = new TextBlock[3]; readonly Border[] pills = new Border[3], under = new Border[3]; readonly Grid body = new Grid(), card = new Grid(); readonly Border veil; readonly StackPanel veilBody = new StackPanel { VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(26, 0, 26, 40) };
		readonly Grid[] view = { new Grid(), new Grid(), new Grid() }; readonly Says room; readonly Entry say; readonly TextBlock heads = Paint.T("", 12.5, Paint.Dim); readonly StackPanel folk = new StackPanel { Margin = new Thickness(14, 0, 8, 14) }, talks = new StackPanel { Margin = new Thickness(8, 6, 4, 8) }; readonly TextBox who; readonly TextBlock whoSaid = Paint.T("", 12.5, Paint.Dim); readonly Grid open = new Grid();
		List<Dictionary<string, object>> friends = new List<Dictionary<string, object>>(), blocked = new List<Dictionary<string, object>>(); readonly Dictionary<string, Dictionary<string, object>> last = new Dictionary<string, Dictionary<string, object>>(); readonly Dictionary<string, int> fresh = new Dictionary<string, int>(); Says alone; Entry reply; string with = "", me = "", shows = ""; int at, unread, most = 300; public int At { get { return at; } }
		public Action SignIn, Help, Changed; public int Friends { get { return friends.Count(f => Jot.S(f, "state") == "friend"); } } public int News { get { return fresh.Values.Sum() + friends.Count(f => Jot.S(f, "state") == "asks"); } } public bool Shown = true;

		public Social(string root, FontFamily f, Func<string> token, Func<int, string> className, Func<int, ImageSource> classPic, Func<string, string> place)
		{
			serif = f; cls = className; pic = classPic; where = place; Width = Wide; line = new ChatLine(root, Dispatcher, token) { State = State, In = In, Event = Event };
			Children.Add(new Border { Background = Paint.A(0.72, 0x07131C), BorderBrush = Paint.A(0.6, 0x1F4A54), BorderThickness = new Thickness(1, 0, 0, 0) }); RowDefinitions.Add(new RowDefinition { Height = new GridLength(48) }); RowDefinitions.Add(new RowDefinition()); Grid.SetRowSpan(Children[0], 2);
			Grid tb = new Grid { Margin = new Thickness(1, 0, 0, 0), Background = Paint.A(0.5, 0x0B1A24) }; double[] w = { 1.02, 0.86, 1.2 }; for (int i = 0; i < 3; ++i) { int n = i; tb.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(w[i], GridUnitType.Star) }); Plate p = tabs[i] = new Plate { Rest = Brushes.Transparent, Over = Paint.A(0.06, 0xFFFFFF), Edge = Brushes.Transparent }; StackPanel q = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center }; TextBlock t = Paint.T(Names[i], 12, Paint.Dim, true); t.FontFamily = serif; t.FontWeight = FontWeights.Bold; t.TextWrapping = TextWrapping.NoWrap; q.Children.Add(t); marks[i] = Paint.T("", 10, Paint.B(0x04171C), true); marks[i].HorizontalAlignment = HorizontalAlignment.Center; marks[i].VerticalAlignment = VerticalAlignment.Center; pills[i] = new Border { MinWidth = 16, Height = 16, CornerRadius = new CornerRadius(8), Background = Paint.TealUp, Padding = new Thickness(4, 0, 4, 0), Margin = new Thickness(4, 0, 0, 0), Child = marks[i], Visibility = Visibility.Collapsed }; q.Children.Add(pills[i]); Grid c = new Grid(); c.Children.Add(q); under[i] = new Border { Height = 2, Background = Paint.Teal, VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(12, 0, 12, 0), Visibility = Visibility.Collapsed }; c.Children.Add(under[i]); p.Face.Child = c; AutomationProperties.SetName(p, Names[i]); p.Click += delegate { Go(n); }; Grid.SetColumn(p, i); tb.Children.Add(p); }
			Children.Add(tb); body.Margin = new Thickness(1, 0, 0, 0); Grid.SetRow(body, 1); Children.Add(body); foreach (Grid g in view) { g.Visibility = Visibility.Collapsed; body.Children.Add(g); }
			Grid a = view[0]; a.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto }); a.RowDefinitions.Add(new RowDefinition()); a.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto }); StackPanel hd = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(14, 11, 14, 9) }; hd.Children.Add(Dot(Paint.Lime)); heads.Margin = new Thickness(8, 0, 0, 0); hd.Children.Add(heads); a.Children.Add(hd);
			room = new Says(false, "Welcome. Talk freely and be kind. Racism, hate, threats, insults, sexual words and links are refused, and multiple offences may result in a ban. Click a name to see that player's profile and character. Others can see yours too.") { Name_ = Profile, Flag = m => Flag(m, say) }; room.Older = b => Past("", b, room); Border rb = new Border { BorderBrush = Paint.A(0.5, 0x1F4A54), BorderThickness = new Thickness(0, 1, 0, 0), Child = room, Margin = new Thickness(0, 0, 0, 10) }; Grid.SetRow(rb, 1); a.Children.Add(rb); say = new Entry("Say something to everyone", most) { Send = (t, done) => Send("", t, say, done) }; Grid.SetRow(say, 2); a.Children.Add(say);
			Grid b1 = view[1]; b1.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto }); b1.RowDefinitions.Add(new RowDefinition()); StackPanel add = new StackPanel { Margin = new Thickness(14, 14, 14, 10) }; add.Children.Add(Paint.T("ADD A FRIEND", 11.5, Paint.Gold, true)); Grid ar = new Grid(); ar.ColumnDefinitions.Add(new ColumnDefinition()); ar.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); Border wb = Gate.Box(out who); who.MaxLength = 20; AutomationProperties.SetName(who, "Username of a friend"); ar.Children.Add(wb); Plate ag = Plate.Of("Add", 62); ag.Height = 38; ag.Margin = new Thickness(8, 5, 0, 0); Grid.SetColumn(ag, 1); ar.Children.Add(ag); add.Children.Add(ar); whoSaid.Margin = new Thickness(0, 7, 0, 0); whoSaid.Text = "Type the username of the other player."; add.Children.Add(whoSaid); b1.Children.Add(add); Action ask = delegate { string n = who.Text.Trim(); if (n == "") return; line.Ask("/chat/friend", new Dictionary<string, object> { { "do", "ask" }, { "name", n } }, delegate (int c, Dictionary<string, object> o) { bool ok = Jot.B(o, "ok"); whoSaid.Foreground = ok ? Paint.Good : Paint.Gold; whoSaid.Text = ok ? Jot.S(o, "state") == "friend" ? "You are friends now." : "Asked. You are friends as soon as " + n + " says yes." : Why(c, o); if (ok) who.Text = ""; }); }; ag.Click += delegate { ask(); }; who.PreviewKeyDown += delegate (object s, KeyEventArgs e) { if (e.Key == Key.Enter) { e.Handled = true; ask(); } };
			ScrollViewer fs = new ScrollViewer { Content = folk, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Focusable = false }; Grid.SetRow(fs, 1); b1.Children.Add(fs); view[2].Children.Add(new ScrollViewer { Content = talks, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Focusable = false }); open.Visibility = Visibility.Collapsed; open.Background = Paint.B(0x081620); view[2].Children.Add(open);
			card.Visibility = Visibility.Collapsed; card.Background = Paint.VGrad(0x0E1F2A, 0x081620); body.Children.Add(card); veil = new Border { Background = Paint.A(0.93, 0x07131C), Child = veilBody }; body.Children.Add(veil); Go(0); State("");
		}
		public void Start() { line.Start(); } public void Stop() { line.Stop(); } public void Nudge() { line.Nudge(); } public void Wear(Dictionary<string, object> f, bool p) { line.Wear(f, p); }
		static Ellipse Dot(Brush b) { return new Ellipse { Width = 8, Height = 8, Fill = b, VerticalAlignment = VerticalAlignment.Center }; }
		static Brush Light(string on) { return on == "game" ? Paint.TealUp : on == "" ? Paint.B(0x4A5B65) : Paint.Lime; }
		string Doing(string on, string place) { string p = on == "game" && place != "" ? where(place) : ""; return on == "game" ? "Playing" + (p != "" ? "  \u00b7  " + p : "") : on == "" ? "Offline" : "Online"; }
		static string Why(int c, Dictionary<string, object> o)
		{
			switch (Jot.S(o, "error"))
			{
				case "words": return "Not sent. Racism, hate, threats, insults and sexual words are not allowed here. This counts as an offence, and multiple offences may result in a ban." + (Jot.N(o, "n") > 1 ? " (" + Jot.N(o, "n") + " so far)" : "");
				case "swear": return "Not sent. Please say it without swearing."; case "contact": return "Not sent. Links, addresses and phone numbers are not allowed."; case "topic": return "Not sent. Please keep politics and religion out of the server chat."; case "signs": return "Not sent. Only Latin letters, numbers, normal punctuation and a few smileys work here."; case "slow down": return "A little slower, please."; case "long": return "That is too long."; case "friend": return "You can only write to friends here."; case "nobody": return "There is no player with that name."; case "self": return "That is you."; case "blocked": return "You have blocked this player."; case "enough": return "That is enough for now. Try again later."; case "gone": return "That is no longer there."; case "empty": return "";
			}
			return c == 0 ? "The chat server did not answer. Please try again." : c == 429 ? "A little slower, please." : "That did not work.";
		}
		void State(string s)
		{
			foreach (Grid g in view) g.IsEnabled = s == "in"; if (s == "in") { veil.Visibility = Visibility.Collapsed; return; } card.Visibility = Visibility.Collapsed; shows = ""; veil.Visibility = Visibility.Visible; if (s == "out" || s == "banned") { me = ""; heads.Text = ""; unread = 0; friends.Clear(); blocked.Clear(); last.Clear(); fresh.Clear(); room.Fill(new List<Msg>(), false); if (with != "") Shut(); Folk(); Talks(); } veilBody.Children.Clear(); string h = s == "out" ? "Sign in to chat" : s == "banned" ? "No chat" : s == "old" ? "Please update" : s == "away" ? "No answer" : "One moment", t = s == "out" ? "Talk with everyone on the server, add friends and write to them alone." : s == "banned" ? "This account has been banned from the chat and from online play." : s == "old" ? "This launcher is too old for the chat server. Install the update, then the chat is back." : s == "away" ? "The chat server cannot be reached right now. It is tried again by itself." : "Connecting to the chat server.";
			TextBlock a = Paint.T(h, 19, Paint.Gold, true), b = Paint.T(t, 13.5, Paint.Dim); a.FontFamily = serif; a.TextAlignment = b.TextAlignment = TextAlignment.Center; b.LineHeight = 20; b.Margin = new Thickness(0, 8, 0, 0); veilBody.Children.Add(a); veilBody.Children.Add(b); if (s == "out") { Plate p = Plate.Of("Sign in", 130); p.HorizontalAlignment = HorizontalAlignment.Center; p.Margin = new Thickness(0, 18, 0, 0); p.Click += delegate { if (SignIn != null) SignIn(); }; veilBody.Children.Add(p); }
		}
		void In(Dictionary<string, object> o)
		{
			me = room.Me = Jot.S(o, "id"); State("in"); Heads(Jot.N(o, "count")); List<Dictionary<string, object>> L = Jot.L(o, "room"); room.Fill(L.Select(Msg.Of).ToList(), L.Count >= 50); friends = Jot.L(o, "friends"); blocked = Jot.L(o, "blocked"); last.Clear(); fresh.Clear(); foreach (Dictionary<string, object> c in Jot.L(o, "chats")) { string id = Jot.S(c, "id"); last[id] = Jot.D(c, "last"); fresh[id] = (int)Jot.N(c, "new"); } Folk(); Talks(); if (with != "") { if (Friend(with) == null) Shut(); else Past(with, 0, alone); }
		}
		void Heads(long n) { heads.Text = n == 1 ? "1 player online" : n + " players online"; }
		Dictionary<string, object> Friend(string id) { return friends.FirstOrDefault(f => Jot.S(f, "id") == id && Jot.S(f, "state") == "friend"); }
		void Event(Dictionary<string, object> e)
		{
			string w = Jot.S(e, "what");
			if (w == "count") Heads(Jot.N(e, "n"));
			else if (w == "say")
			{
				string r = Jot.S(e, "room"); Dictionary<string, object> d = Jot.D(e, "m"); Msg m = Msg.Of(d); if (r == "") { room.Add(m); if (!(at == 0 && Seen) && m.Who != me) { ++unread; Pills(); } return; }
				last[r] = d; if (r == with && alone != null) { alone.Add(m); if (at == 2 && Seen) Read(r, m.Id); else if (m.Who != me) Bump(r); } else if (m.Who != me) Bump(r); Talks();
			}
			else if (w == "gone") { long id = Jot.N(e, "id"); room.Cut(id); if (alone != null) alone.Cut(id); }
			else if (w == "friends") { friends = Jot.L(e, "friends"); Folk(); Talks(); if (with != "" && Friend(with) == null) Shut(); else if (with != "") Head(); if (shows != "" && card.Visibility == Visibility.Visible) Profile(shows); }
			else if (w == "seen") { fresh[Jot.S(e, "room")] = 0; Talks(); }
			else if (w == "warned") { string t = "A message of yours was removed after a report. Multiple offences may result in a ban."; say.Say(t, Paint.Coral, 0); if (reply != null) reply.Say(t, Paint.Coral, 0); }
		}
		bool Seen { get { Window q = Window.GetWindow(this); return Shown && q != null && q.WindowState != WindowState.Minimized; } }
		void Bump(string r) { int n; fresh.TryGetValue(r, out n); fresh[r] = n + 1; Pills(); }
		void Read(string r, long id) { fresh[r] = 0; Pills(); if (id > 0) line.Ask("/chat/seen", new Dictionary<string, object> { { "id", r }, { "upto", id } }, null); }
		void Pills()
		{
			int[] n = { unread, friends.Count(f => Jot.S(f, "state") == "asks"), fresh.Values.Sum() }; for (int i = 0; i < 3; ++i) { marks[i].Text = n[i] > 99 ? "99+" : n[i].ToString(); pills[i].Visibility = n[i] > 0 ? Visibility.Visible : Visibility.Collapsed; } if (Changed != null) Changed();
		}
		public void Go(int n)
		{
			at = n; for (int i = 0; i < 3; ++i) { view[i].Visibility = i == n ? Visibility.Visible : Visibility.Collapsed; under[i].Visibility = view[i].Visibility; ((TextBlock)((StackPanel)((Grid)tabs[i].Face.Child).Children[0]).Children[0]).Foreground = i == n ? Paint.Teal : Paint.Dim; } card.Visibility = Visibility.Collapsed; shows = ""; Look();
		}
		public void Look() { if (!Shown) return; if (at == 0) unread = 0; if (at == 2 && with != "" && alone != null) Read(with, alone.Last); Pills(); }
		public bool Back() { if (card.Visibility == Visibility.Visible) { card.Visibility = Visibility.Collapsed; shows = ""; return true; } if (at == 2 && with != "") { Shut(); return true; } return false; }
		void Send(string to, string t, Entry from, Action<bool> done)
		{
			line.Ask("/chat/say", new Dictionary<string, object> { { "to", to }, { "say", t } }, delegate (int c, Dictionary<string, object> o) { bool ok = c == 200 && Jot.N(o, "id") > 0; if (!ok) from.Say(Why(c, o), Jot.S(o, "error") == "words" ? Paint.Coral : Paint.Gold, Jot.S(o, "error") == "words" ? 20 : 7); done(ok); });
		}
		void Past(string id, long before, Says to)
		{
			Dictionary<string, object> b = new Dictionary<string, object> { { "id", id } }; if (before > 0) b["before"] = before; line.Ask("/chat/past", b, delegate (int c, Dictionary<string, object> o) { if (c != 200 || Jot.S(o, "error") != "") return; List<Msg> L = Jot.L(o, "says").Select(Msg.Of).ToList(); if (before > 0) to.Before(L, L.Count >= 50); else { to.Fill(L, L.Count >= 50); if (to == alone && at == 2 && Seen) Read(with, to.Last); } });
		}
		void Flag(Msg m, Entry from) { from.Question("Report this message? We then see it together with the five messages before it.", "Report", delegate { line.Ask("/chat/flag", new Dictionary<string, object> { { "id", m.Id } }, delegate (int c, Dictionary<string, object> o) { bool ok = Jot.B(o, "ok"); from.Say(ok ? "Thank you. We look at every report." : Why(c, o), ok ? Paint.Good : Paint.Gold, 7); if (ok) { room.Cut(m.Id); if (alone != null) alone.Cut(m.Id); } }); }); }

		static Plate Line_() { Plate p = new Plate { Rest = Brushes.Transparent, Over = Paint.A(0.07, 0xFFFFFF), Edge = Brushes.Transparent, Margin = new Thickness(-6, 1, 0, 1) }; p.Face.CornerRadius = new CornerRadius(4); p.Face.Padding = new Thickness(6, 6, 6, 6); return p; }
		FrameworkElement Face(int c, string name, double z, Brush light)
		{
			Grid g = new Grid { Width = z, Height = z, VerticalAlignment = VerticalAlignment.Center }; g.Children.Add(new Ellipse { Stroke = Paint.A(0.8, 0x1F6A78), StrokeThickness = 1.5, Fill = Paint.VGrad(0x16343E, 0x0A1820) }); ImageSource s = c >= 0 ? pic(c) : null; double q = Math.Round(z * 0.14), r = z / 2 - q;
			if (s != null) { Image im = new Image { Source = s, Stretch = Stretch.Uniform, Margin = new Thickness(q), Clip = new EllipseGeometry(new Point(r, r), r, r) }; RenderOptions.SetBitmapScalingMode(im, BitmapScalingMode.HighQuality); g.Children.Add(im); } else { TextBlock t = Paint.T(name == "" ? "?" : name.Substring(0, 1).ToUpperInvariant(), z * 0.42, Paint.Gold, true); t.FontFamily = serif; t.HorizontalAlignment = HorizontalAlignment.Center; t.VerticalAlignment = VerticalAlignment.Center; g.Children.Add(t); }
			if (light != null) g.Children.Add(new Ellipse { Width = z * 0.3, Height = z * 0.3, Fill = light, Stroke = Paint.B(0x07131C), StrokeThickness = 2, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Bottom }); return g;
		}
		static TextBlock One(string s, double z, Brush b, bool bold) { TextBlock t = Paint.T(s, z, b, bold); t.TextWrapping = TextWrapping.NoWrap; t.TextTrimming = TextTrimming.CharacterEllipsis; return t; }
		Plate Person(Dictionary<string, object> f, string under_, params UIElement[] right)
		{
			string id = Jot.S(f, "id"), n = Jot.S(f, "name"); Plate p = Line_(); DockPanel d = new DockPanel(); FrameworkElement a = Face((int)(f.ContainsKey("cls") ? Jot.N(f, "cls") : -1), n, 36, Jot.S(f, "state") == "friend" ? Light(Jot.S(f, "on")) : null); d.Children.Add(a); foreach (UIElement u in right) { DockPanel.SetDock(u, Dock.Right); d.Children.Add(u); } StackPanel t = new StackPanel { Margin = new Thickness(10, 0, 6, 0), VerticalAlignment = VerticalAlignment.Center }; t.Children.Add(One(n, 14, Paint.Text, true)); t.Children.Add(One(under_, 12, Paint.Dim, false)); d.Children.Add(t); p.Face.Child = d; AutomationProperties.SetName(p, n); p.Click += delegate { Profile(id); }; return p;
		}
		static Plate Mini(string data, string tip, Brush c, Action a) { Plate p = new Plate { Width = 30, Height = 30, Margin = new Thickness(4, 0, 0, 0), VerticalAlignment = VerticalAlignment.Center, ToolTip = tip }; p.Face.CornerRadius = new CornerRadius(4); p.Face.Child = new WpfPath { Data = Geometry.Parse(data), Stroke = c, StrokeThickness = 1.5, StrokeStartLineCap = PenLineCap.Round, StrokeEndLineCap = PenLineCap.Round, StrokeLineJoin = PenLineJoin.Round, Width = 14, Height = 13, Stretch = Stretch.Uniform, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center }; AutomationProperties.SetName(p, tip); p.Click += delegate (object s, RoutedEventArgs e) { e.Handled = true; a(); }; return p; }
		void Do(string path, string id, string k, object v) { line.Ask(path, new Dictionary<string, object> { { "id", id }, { k, v } }, delegate (int c, Dictionary<string, object> o) { if (Jot.B(o, "ok") && path == "/chat/block") { blocked = Jot.L(o, "blocked"); List<Dictionary<string, object>> L = Jot.L(o, "room"); room.Fill(L.Select(Msg.Of).ToList(), L.Count >= 50); Folk(); } if (shows == id && card.Visibility == Visibility.Visible) Profile(id); }); }
		void Folk()
		{
			folk.Children.Clear(); Func<string, bool, TextBlock> head = delegate (string s, bool f) { TextBlock t = Paint.T(s, 11.5, Paint.Gold, true); t.Margin = new Thickness(0, f ? 2 : 14, 0, 4); return t; }; List<Dictionary<string, object>> asks = friends.Where(f => Jot.S(f, "state") == "asks").ToList(), yes = friends.Where(f => Jot.S(f, "state") == "friend").OrderBy(f => Jot.S(f, "name"), StringComparer.OrdinalIgnoreCase).ToList(), on = yes.Where(f => Jot.S(f, "on") != "").ToList(), off = yes.Where(f => Jot.S(f, "on") == "").ToList(), wait = friends.Where(f => Jot.S(f, "state") == "asked").ToList(); bool first = true;
			if (asks.Count > 0) { folk.Children.Add(head("WANTS TO BE YOUR FRIEND", first)); first = false; foreach (Dictionary<string, object> f in asks) { string id = Jot.S(f, "id"); folk.Children.Add(Person(f, "Soul Level " + Jot.N(f, "level"), Mini("M2,2 L12,12 M12,2 L2,12", "No", Paint.Coral, delegate { Do("/chat/friend", id, "do", "no"); }), Mini("M1,7 L5,11 L13,2", "Yes", Paint.Lime, delegate { Do("/chat/friend", id, "do", "yes"); }))); } }
			foreach (List<Dictionary<string, object>> L in new[] { on, off }) if (L.Count > 0) { folk.Children.Add(head((L == on ? "ONLINE  \u00b7  " : "OFFLINE  \u00b7  ") + L.Count, first)); first = false; foreach (Dictionary<string, object> f in L) { string id = Jot.S(f, "id"); folk.Children.Add(Person(f, Doing(Jot.S(f, "on"), Jot.S(f, "place")), Mini("M1,1 L15,1 L15,11 L7,11 L4,14 L4,11 L1,11 Z", "Private chat", Paint.TealUp, delegate { Chat(id); }))); } }
			if (yes.Count == 0) { TextBlock t = Paint.T("No friends yet. Add somebody by username, or click a name in the server chat.", 13, Paint.Dim); t.LineHeight = 19; t.Margin = new Thickness(0, first ? 4 : 14, 6, 0); folk.Children.Add(t); first = false; }
			if (wait.Count > 0) { folk.Children.Add(head("WAITING FOR AN ANSWER", false)); foreach (Dictionary<string, object> f in wait) { string id = Jot.S(f, "id"); folk.Children.Add(Person(f, "Has not answered yet", Mini("M2,2 L12,12 M12,2 L2,12", "Take it back", Paint.Dim, delegate { Do("/chat/friend", id, "do", "drop"); }))); } }
			if (blocked.Count > 0) { folk.Children.Add(head("BLOCKED", false)); foreach (Dictionary<string, object> f in blocked) { string id = Jot.S(f, "id"); DockPanel d = new DockPanel { Margin = new Thickness(0, 3, 6, 3) }; Plate u = Says.Small("Unblock"); u.Click += delegate { Do("/chat/block", id, "on", false); }; DockPanel.SetDock(u, Dock.Right); d.Children.Add(u); TextBlock t = One(Jot.S(f, "name"), 13.5, Paint.Dim, false); t.VerticalAlignment = VerticalAlignment.Center; d.Children.Add(t); folk.Children.Add(d); } }
			Plate help = Says.Small("How to play with a friend"); help.HorizontalAlignment = HorizontalAlignment.Left; help.Margin = new Thickness(0, 18, 0, 0); help.Click += delegate { if (Help != null) Help(); }; folk.Children.Add(help); Pills();
		}
		void Talks()
		{
			talks.Children.Clear(); List<string> ids = last.Keys.Where(k => Friend(k) != null).OrderByDescending(k => Jot.N(last[k], "id")).ToList(); foreach (Dictionary<string, object> f in friends) if (Jot.S(f, "state") == "friend" && !ids.Contains(Jot.S(f, "id"))) ids.Add(Jot.S(f, "id")); foreach (string gone in fresh.Keys.Where(k => Friend(k) == null).ToList()) fresh.Remove(gone);
			if (ids.Count == 0) { TextBlock t = Paint.T("Private chats are for friends. Add somebody in the Friends tab, or click a name in the server chat and choose Add friend.", 13, Paint.Dim); t.LineHeight = 19; t.Margin = new Thickness(6, 8, 10, 0); talks.Children.Add(t); }
			foreach (string id0 in ids)
			{
				string id = id0; Dictionary<string, object> f = Friend(id), m; last.TryGetValue(id, out m); int n; fresh.TryGetValue(id, out n); Plate p = Line_(); p.Margin = new Thickness(0, 1, 0, 1); DockPanel d = new DockPanel(); d.Children.Add(Face((int)Jot.N(f, "cls"), Jot.S(f, "name"), 38, Light(Jot.S(f, "on")))); StackPanel r = new StackPanel { VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(6, 0, 0, 0) }; if (m != null) { TextBlock c = One(Msg.Of(m).Clock_, 10.5, Paint.Dim, false); c.HorizontalAlignment = HorizontalAlignment.Right; r.Children.Add(c); } if (n > 0) { TextBlock c = Paint.T(n.ToString(), 10, Paint.B(0x04171C), true); c.HorizontalAlignment = HorizontalAlignment.Center; c.VerticalAlignment = VerticalAlignment.Center; r.Children.Add(new Border { MinWidth = 16, Height = 16, CornerRadius = new CornerRadius(8), Background = Paint.TealUp, Padding = new Thickness(4, 0, 4, 0), Margin = new Thickness(0, 3, 0, 0), HorizontalAlignment = HorizontalAlignment.Right, Child = c }); } DockPanel.SetDock(r, Dock.Right); d.Children.Add(r); StackPanel t = new StackPanel { Margin = new Thickness(10, 0, 0, 0), VerticalAlignment = VerticalAlignment.Center }; t.Children.Add(One(Jot.S(f, "name"), 14, Paint.Text, true)); t.Children.Add(One(m == null ? "Write something" : (Jot.S(m, "who") == me ? "You: " : "") + Jot.S(m, "say"), 12.5, n > 0 ? Paint.Text : Paint.Dim, n > 0)); d.Children.Add(t); p.Face.Child = d; AutomationProperties.SetName(p, "Chat with " + Jot.S(f, "name")); p.Click += delegate { Chat(id); }; talks.Children.Add(p);
			}
			Pills();
		}
		TextBlock topName, topSub; Ellipse topDot;
		void Head() { Dictionary<string, object> f = Friend(with); if (f == null || topName == null) return; topName.Text = Jot.S(f, "name"); topSub.Text = Doing(Jot.S(f, "on"), Jot.S(f, "place")); topDot.Fill = Light(Jot.S(f, "on")); }
		void Shut() { with = ""; alone = null; reply = null; open.Children.Clear(); open.Visibility = Visibility.Collapsed; Talks(); }
		public void Chat(string id)
		{
			if (Friend(id) == null) return; with = id; Go(2); open.Children.Clear(); open.RowDefinitions.Clear(); open.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto }); open.RowDefinitions.Add(new RowDefinition()); open.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto }); DockPanel h = new DockPanel { Margin = new Thickness(8, 8, 14, 8) }; Plate b = Mini("M8,1 L2,7 L8,13", "Back to all chats", Paint.Text, Shut); b.Rest = Brushes.Transparent; b.Edge = Brushes.Transparent; b.Margin = new Thickness(0, 0, 4, 0); h.Children.Add(b); Plate nm = Line_(); nm.Margin = new Thickness(0); StackPanel t = new StackPanel(); topName = One("", 15, Paint.Text, true); StackPanel s = new StackPanel { Orientation = Orientation.Horizontal }; topDot = Dot(Paint.Dim); s.Children.Add(topDot); topSub = One("", 12, Paint.Dim, false); topSub.Margin = new Thickness(6, 0, 0, 0); s.Children.Add(topSub); t.Children.Add(topName); t.Children.Add(s); nm.Face.Child = t; nm.ToolTip = "Show profile"; nm.Click += delegate { Profile(id); }; h.Children.Add(nm); open.Children.Add(h);
			alone = new Says(true, "This chat is between the two of you. The same rules apply: every message is checked for forbidden words, and we see a message only if one of you reports it or if it is refused as an offence. Messages are kept for 30 days.") { Me = me, Name_ = Profile }; Says mine = alone; Entry e = reply = new Entry("Write a message", most); e.Send = (x, done) => Send(id, x, e, done); alone.Flag = m => Flag(m, e); alone.Older = q => Past(id, q, mine); Border rb = new Border { BorderBrush = Paint.A(0.5, 0x1F4A54), BorderThickness = new Thickness(0, 1, 0, 0), Child = alone, Margin = new Thickness(0, 0, 0, 10) }; Grid.SetRow(rb, 1); open.Children.Add(rb); Grid.SetRow(e, 2); open.Children.Add(e); open.Visibility = Visibility.Visible; Head(); Past(id, 0, alone); e.Take();
		}
		public void Try(string what, string s) { if (what == "say") (with != "" ? reply : say).Type(s); else if (what == "flag") Flag(room.End, say); else if (what == "add") { who.Text = s; } }
		public void Profile(string id) { shows = id; line.Ask("/chat/who", new Dictionary<string, object> { { "id", id } }, delegate (int c, Dictionary<string, object> o) { if (shows != id) return; if (c != 200 || Jot.S(o, "id") == "") { shows = ""; if (at == 0) say.Say(Why(c, o), Paint.Gold, 6); return; } Draw(o); }); }
		void Draw(Dictionary<string, object> o)
		{
			bool was = card.Visibility == Visibility.Visible; string id = Jot.S(o, "id"), name = Jot.S(o, "name"), on = Jot.S(o, "on"), link = Jot.S(o, "link"); Dictionary<string, object> f = Jot.D(o, "face"); bool has = Jot.N(f, "level") > 0, shut = Jot.B(o, "blocked"); int c = f.ContainsKey("cls") ? (int)Jot.N(f, "cls") : -1; card.Children.Clear(); StackPanel p = new StackPanel { Margin = new Thickness(20, 14, 16, 20) }; card.Children.Add(new ScrollViewer { Content = p, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Focusable = false });
			Plate x = Mini("M2,2 L12,12 M12,2 L2,12", "Close the profile", Paint.Dim, delegate { Back(); }); x.HorizontalAlignment = HorizontalAlignment.Right; x.Rest = Brushes.Transparent; x.Edge = Brushes.Transparent; Grid top = new Grid(); StackPanel h = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 6, 34, 0) }; h.Children.Add(Face(c, name, 62, Light(on))); StackPanel t = new StackPanel { Margin = new Thickness(14, 0, 0, 0), VerticalAlignment = VerticalAlignment.Center }; TextBlock n = One(name, 19, Paint.Gold, true); n.FontFamily = serif; n.MaxWidth = 180; t.Children.Add(n); TextBlock d = Paint.T(Doing(on, Jot.S(f, "place")), 12.5, on == "" ? Paint.Dim : Light(on)); d.MaxWidth = 180; d.Margin = new Thickness(0, 3, 0, 0); t.Children.Add(d); h.Children.Add(t); top.Children.Add(h); x.VerticalAlignment = VerticalAlignment.Top; top.Children.Add(x); p.Children.Add(top);
			p.Children.Add(new Border { Height = 1, Background = Paint.A(0.6, 0x7A6433), Margin = new Thickness(0, 16, 4, 14) });
			if (!has) { TextBlock e = Paint.T("No character to show yet.", 13.5, Paint.Dim); p.Children.Add(e); }
			else
			{
				p.Children.Add(Paint.T("CHARACTER", 11.5, Paint.Gold, true)); TextBlock hn = One(Jot.S(f, "hero") == "" ? "Nameless" : Jot.S(f, "hero"), 18, Paint.Text, true); hn.Margin = new Thickness(0, 4, 0, 0); p.Children.Add(hn); long cy = Jot.N(f, "cycle"); string k = c >= 0 ? cls(c) : ""; p.Children.Add(One((k == "" ? "" : k + "  \u00b7  ") + (Jot.B(f, "soul") ? "Soul form" : "Body form") + (cy > 0 ? "  \u00b7  New Game +" + cy : ""), 13, Paint.Dim, false));
				Grid two = new Grid { Margin = new Thickness(0, 12, 4, 4) }; two.ColumnDefinitions.Add(new ColumnDefinition()); two.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(8) }); two.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.35, GridUnitType.Star) }); string[] a = { "SOUL LEVEL", "SOULS" }, v = { Jot.N(f, "level").ToString(), Jot.N(f, "souls").ToString("N0", System.Globalization.CultureInfo.InvariantCulture) }; for (int i = 0; i < 2; ++i) { StackPanel q = new StackPanel(); q.Children.Add(Paint.T(a[i], 10.5, Paint.Dim, true)); TextBlock z = One(v[i], 21, Paint.TealUp, true); q.Children.Add(z); Border b = new Border { Background = Paint.VGrad(0x0E2A33, 0x0A1E27), BorderBrush = Paint.A(0.7, 0x1F4A54), BorderThickness = new Thickness(1), CornerRadius = new CornerRadius(4), Padding = new Thickness(12, 8, 10, 8), Child = q }; Grid.SetColumn(b, i * 2); two.Children.Add(b); } p.Children.Add(two);
				object sv; object[] st = f.TryGetValue("stat", out sv) ? sv as object[] : null; if (st != null && st.Length == 8) { TextBlock at_ = Paint.T("ATTRIBUTES", 11.5, Paint.Gold, true); at_.Margin = new Thickness(0, 14, 0, 4); p.Children.Add(at_); for (int i = 0; i < 8; ++i) { int s = 0; try { s = Convert.ToInt32(st[i]); } catch (Exception) { } Grid g = new Grid { Margin = new Thickness(0, 3, 4, 3) }; g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(92) }); g.ColumnDefinitions.Add(new ColumnDefinition()); g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(34) }); g.Children.Add(Paint.T(Stat[i], 13, Paint.Text)); Grid bar = new Grid { Height = 6, VerticalAlignment = VerticalAlignment.Center }; bar.Children.Add(new Border { CornerRadius = new CornerRadius(3), Background = Paint.A(0.8, 0x14303A) }); Grid fill = new Grid(); fill.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(Math.Max(1, s), GridUnitType.Star) }); fill.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(Math.Max(0, 99 - s), GridUnitType.Star) }); fill.Children.Add(new Border { CornerRadius = new CornerRadius(3), Background = Paint.Teal }); bar.Children.Add(fill); Grid.SetColumn(bar, 1); g.Children.Add(bar); TextBlock nr = Paint.T(s.ToString(), 13, Paint.Text, true); nr.HorizontalAlignment = HorizontalAlignment.Right; Grid.SetColumn(nr, 2); g.Children.Add(nr); p.Children.Add(g); } }
			}
			if (link != "me")
			{
				WrapPanel w = new WrapPanel { Margin = new Thickness(0, 18, 0, 0) }; Action<string, Brush, Action> add = delegate (string s, Brush e, Action go) { Plate b = Plate.Of(s, double.NaN); b.Height = 36; ((TextBlock)b.Face.Child).Margin = new Thickness(14, 0, 14, 0); b.Edge = e; b.Margin = new Thickness(0, 0, 8, 8); b.Click += delegate { go(); }; w.Children.Add(b); };
				if (!shut) { if (link == "friend") { add("Private chat", Paint.Teal, delegate { Chat(id); }); add("Remove friend", Paint.Line, delegate { Do("/chat/friend", id, "do", "drop"); }); } else if (link == "asks") { add("Accept as friend", Paint.Teal, delegate { Do("/chat/friend", id, "do", "yes"); }); add("No", Paint.Line, delegate { Do("/chat/friend", id, "do", "no"); }); } else if (link == "asked") add("Asked. Take it back", Paint.Line, delegate { Do("/chat/friend", id, "do", "drop"); }); else add("Add friend", Paint.Teal, delegate { Do("/chat/friend", id, "do", "ask"); }); } add(shut ? "Unblock" : "Block", Paint.Line, delegate { Do("/chat/block", id, "on", !shut); }); p.Children.Add(w); if (shut) p.Children.Add(Paint.T("Blocked. You do not see this player's messages, and they cannot ask you to be friends.", 12.5, Paint.Dim));
			}
			card.Visibility = Visibility.Visible; if (!was) { card.Opacity = 0; Paint.To(card, UIElement.OpacityProperty, 1, 170); } else { card.BeginAnimation(UIElement.OpacityProperty, null); card.Opacity = 1; }
		}
	}
}
