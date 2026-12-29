using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Net;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;
using System.Web.Script.Serialization;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Shapes;
using System.Windows.Threading;
using Microsoft.Win32;
using IOPath = System.IO.Path;
using WpfPath = System.Windows.Shapes.Path;

namespace DsPack
{
	static class DsHome
	{
		public const string Engine = "RudesDemonsSoulsEngine"; const string Key = "Software\\DsPack";
		public static void Remember(string to, string version) { try { using (RegistryKey k = Registry.CurrentUser.CreateSubKey(Key)) { k.SetValue("To", to); k.SetValue("Version", version ?? ""); } } catch (Exception) { } }
		public static string Find()
		{
			try { string here = IOPath.GetDirectoryName(System.Windows.Forms.Application.ExecutablePath); if (Work.Installed(here)) return here; } catch (Exception) { }
			try { using (RegistryKey k = Registry.CurrentUser.OpenSubKey(Key)) { string to = k == null ? null : k.GetValue("To") as string; if (to != null && Work.Installed(to)) return to; } } catch (Exception) { }
			return null;
		}
		public static string Version(string to) { try { string p = IOPath.Combine(to, "version.txt"); return File.Exists(p) ? File.ReadAllText(p).Trim() : ""; } catch (Exception) { return ""; } }
		public static string Line(string name) { try { string p = IOPath.Combine(IOPath.GetDirectoryName(System.Windows.Forms.Application.ExecutablePath), name); if (File.Exists(p)) { string s = File.ReadAllText(p).Trim(); if (s != "") return s; } } catch (Exception) { } try { using (Stream st = System.Reflection.Assembly.GetExecutingAssembly().GetManifestResourceStream(name)) if (st != null) using (StreamReader r = new StreamReader(st)) return r.ReadToEnd().Trim(); } catch (Exception) { } return ""; }
		static string Baked(string name) { try { using (Stream st = System.Reflection.Assembly.GetExecutingAssembly().GetManifestResourceStream(name)) if (st != null) using (StreamReader r = new StreamReader(st)) return r.ReadToEnd().Trim(); } catch (Exception) { } return ""; }
		public static bool Safe(string u) { Uri a; if (!Uri.TryCreate(u, UriKind.Absolute, out a) || a.UserInfo != "") return false; string h = a.Host.ToLowerInvariant(); return a.Scheme == "https" ? h == "rudeengines.app" || h.EndsWith(".rudeengines.app") : a.Scheme == "http" && h == "127.0.0.1"; }
		public static string Net(string name) { string u = Line(name); if (!Safe(u)) u = Baked(name); return !Safe(u) ? "" : u.EndsWith("/") ? u : u + "/"; }
		public static bool Flag(string name, bool def) { try { using (RegistryKey k = Registry.CurrentUser.OpenSubKey(Key)) { object v = k == null ? null : k.GetValue(name); return v == null ? def : v.ToString() == "1"; } } catch (Exception) { return def; } }
		public static void SetFlag(string name, bool on) { try { using (RegistryKey k = Registry.CurrentUser.CreateSubKey(Key)) k.SetValue(name, on ? "1" : "0"); } catch (Exception) { } }
	}

	class Secure : WebClient
	{
		protected override WebRequest GetWebRequest(Uri u) { if (!DsHome.Safe(u.AbsoluteUri)) throw new WebException("This address is not secure."); WebRequest r = base.GetWebRequest(u); HttpWebRequest h = r as HttpWebRequest; if (h != null) h.AllowAutoRedirect = false; return r; }
	}

	class Pad
	{
		[StructLayout(LayoutKind.Sequential)] struct GAMEPAD { public ushort wButtons; public byte bLeft; public byte bRight; public short lx, ly, rx, ry; }
		[StructLayout(LayoutKind.Sequential)] struct STATE { public uint packet; public GAMEPAD pad; }
		[DllImport("xinput1_4.dll", EntryPoint = "XInputGetState")] static extern int Get14(int i, ref STATE s);
		[DllImport("xinput9_1_0.dll", EntryPoint = "XInputGetState")] static extern int Get91(int i, ref STATE s);
		static bool use14 = true;
		static int Read(int i, ref STATE s) { if (use14) { try { return Get14(i, ref s); } catch (Exception) { use14 = false; } } try { return Get91(i, ref s); } catch (Exception) { return -1; } }

		readonly Window w; readonly DispatcherTimer t = new DispatcherTimer(); ushort was; int hold;
		public Action Default, Back, Start; public Action<int> Bump;
		public Pad(Window win) { w = win; t.Interval = TimeSpan.FromMilliseconds(80); t.Tick += Tick; t.Start(); w.Closed += delegate { t.Stop(); }; }
		void Tick(object s, EventArgs e)
		{
			if (!w.IsActive) { was = 0xFFFF; hold = 1; return; }
			STATE st = new STATE(); bool ok = false; for (int i = 0; i < 4; ++i) { if (Read(i, ref st) == 0) { ok = true; break; } } if (!ok) { was = 0; return; }
			ushort b = st.pad.wButtons;
			int dx = (b & 0x0008) != 0 ? 1 : (b & 0x0004) != 0 ? -1 : 0; int dy = (b & 0x0002) != 0 ? 1 : (b & 0x0001) != 0 ? -1 : 0;
			if (dx == 0) { if (st.pad.lx > 16000) dx = 1; else if (st.pad.lx < -16000) dx = -1; }
			if (dy == 0) { if (st.pad.ly < -16000) dy = 1; else if (st.pad.ly > 16000) dy = -1; }
			if (dx == 0 && dy == 0) hold = 0; else { ++hold; if (hold == 1 || (hold >= 6 && hold % 2 == 0)) Move(dx, dy); }
			ushort nb = (ushort)(b & ~was);
			if ((nb & 0x1000) != 0) Invoke();
			if ((nb & 0x2000) != 0 && Back != null) Back();
			if ((nb & 0x0100) != 0 && Bump != null) Bump(-1);
			if ((nb & 0x0200) != 0 && Bump != null) Bump(1);
			if ((nb & 0x0010) != 0 && Start != null) Start();
			was = b;
		}
		void Move(int dx, int dy)
		{
			FrameworkElement f = Keyboard.FocusedElement as FrameworkElement;
			if (f == null || f == w) { if (Default != null) Default(); return; }
			FocusNavigationDirection d = dy < 0 ? FocusNavigationDirection.Up : dy > 0 ? FocusNavigationDirection.Down : dx < 0 ? FocusNavigationDirection.Left : FocusNavigationDirection.Right;
			try { f.MoveFocus(new TraversalRequest(d)); } catch (Exception) { }
		}
		void Invoke()
		{
			ButtonBase bb = Keyboard.FocusedElement as ButtonBase; if (bb == null) { if (Default != null) Default(); return; }
			try { PresentationSource src = PresentationSource.FromVisual(bb); if (src == null) return; bb.RaiseEvent(new KeyEventArgs(Keyboard.PrimaryDevice, src, 0, Key.Space) { RoutedEvent = Keyboard.KeyDownEvent }); bb.RaiseEvent(new KeyEventArgs(Keyboard.PrimaryDevice, src, 0, Key.Space) { RoutedEvent = Keyboard.KeyUpEvent }); } catch (Exception) { }
		}
	}

	class Launcher : System.Windows.Window
	{
		[DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int a, ref int v, int n);
		readonly string to; readonly Book book; readonly string data; readonly TextBlock news = Paint.T("", 13, Paint.Dim);
		readonly Grid pages = new Grid(); readonly List<FrameworkElement> page = new List<FrameworkElement>(); readonly List<Plate> tabs = new List<Plate>(); readonly Control[] firstOf = new Control[3];
		StackPanel playBtns; Border patchPanel, patchFill, patchTrack; TextBlock patchRate, patchFile, patchPct, patchHead; ScaleTransform patchGrow; bool patching, making; int maker; Perch perch; double runShare; string runTitle = "", runPart = "", runText = "", runUnder = ""; Hold play; string mine = "", skip = "";
		readonly Border mark = new Border { Height = 3, Background = Paint.Teal, HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Bottom, CornerRadius = new CornerRadius(1.5) };
		Dictionary<string, object> comp; int at; Pad pad; internal static FontFamily Serif; Account acct; string fault = ""; bool asking; Drawer drawer; Social social; bool wide, over; Plate talk; Ellipse talkDot; TextBlock pals; string wore = ""; Sheet home, told, wished; string toldOf = ""; FrameworkElement lit, me, gearBtn; Action who; readonly Dictionary<string, FrameworkElement> cards = new Dictionary<string, FrameworkElement>(); readonly Dictionary<FrameworkElement, Spring> kick = new Dictionary<FrameworkElement, Spring>();

		const double Main_ = 1180;
		public Launcher(string folder, Book b, string dataFolder)
		{
			to = folder; book = b; data = dataFolder; Title = DsHome.Engine; over = SystemParameters.WorkArea.Width < Main_ + Social.Wide || Environment.GetEnvironmentVariable("RDSE_NARROW") == "1"; wide = !over && DsHome.Flag("chat", true); Width = Main_ + (wide ? Social.Wide : 0); Height = 710; WindowStyle = WindowStyle.None; ResizeMode = ResizeMode.CanMinimize; WindowStartupLocation = WindowStartupLocation.CenterScreen; Background = Paint.Back; AllowsTransparency = false; FontFamily = new FontFamily("Segoe UI Variable Display, Segoe UI"); UseLayoutRounding = true;
			try { using (System.Drawing.Icon i = System.Drawing.Icon.ExtractAssociatedIcon(System.Windows.Forms.Application.ExecutablePath)) Icon = Imaging.CreateBitmapSourceFromHIcon(i.Handle, Int32Rect.Empty, BitmapSizeOptions.FromEmptyOptions()); } catch (Exception) { }
			SourceInitialized += delegate { try { int d = 1, nob = 1; IntPtr h = new WindowInteropHelper(this).Handle; DwmSetWindowAttribute(h, 20, ref d, 4); DwmSetWindowAttribute(h, 38, ref nob, 4); } catch (Exception) { } };
			Comp(); LoadFonts(); acct = Account.Load(to);
			Resources.Add(typeof(ScrollBar), Paint.ScrollStyle());
			Grid root = new Grid(); Content = root; Backdrop(root);
			root.ColumnDefinitions.Add(new ColumnDefinition()); root.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(64) }); root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(2) }); root.RowDefinitions.Add(new RowDefinition());

			Border bar = new Border { Background = Paint.VGrad(0x0E2029, 0x091520), Effect = Paint.Shadow(14, 3, 0.5) }; Grid.SetColumnSpan(bar, 2); root.Children.Add(bar); bar.MouseLeftButtonDown += delegate { try { DragMove(); } catch (InvalidOperationException) { } };
			Grid bg = new Grid { Margin = new Thickness(26, 0, 12, 0) }; bar.Child = bg;
			bg.Children.Add(Logo());
			Grid navWrap = new Grid { HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(118, 0, 0, 0) }; bg.Children.Add(navWrap); StackPanel tb = new StackPanel { Orientation = Orientation.Horizontal }; navWrap.Children.Add(tb);
			string[] names = { "PLAY", "CLASSES", "ITEMS" }; for (int i = 0; i < names.Length; ++i) { int n = i; Plate p = new Plate { Height = 64, Width = 120, Rest = Brushes.Transparent, Over = Paint.A(0.05, 0xFFFFFF), Edge = Brushes.Transparent }; p.Face.CornerRadius = new CornerRadius(0); TextBlock t = Paint.T(Space(names[i]), 16, Paint.Dim, true); t.FontFamily = Serif; t.FontWeight = FontWeights.Black; t.HorizontalAlignment = HorizontalAlignment.Center; t.VerticalAlignment = VerticalAlignment.Center; p.Face.Child = t; p.Click += delegate { Go(n); }; tb.Children.Add(p); tabs.Add(p); } navWrap.Children.Add(mark); mark.Width = 0;
			StackPanel win = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right }; bg.Children.Add(win); win.Children.Add(ProfileChip());
			Border verp = new Border { Background = Paint.TealLo, BorderBrush = Paint.Teal, BorderThickness = new Thickness(1), Height = 26, Margin = new Thickness(0, 0, 14, 0), VerticalAlignment = VerticalAlignment.Center, Padding = new Thickness(12, 0, 12, 0) }; TextBlock ver = Paint.T(DsHome.Version(to) == "" ? "V0.0.1" : DsHome.Version(to).ToUpperInvariant(), 11.5, Paint.TealUp, true); ver.VerticalAlignment = VerticalAlignment.Center; verp.Child = ver; verp.SizeChanged += delegate { verp.Clip = Paint.Chamfer(verp.ActualWidth, verp.ActualHeight, 8); }; win.Children.Add(verp);
			talk = IconBtn("M 1,1 L 15,1 L 15,11 L 8,11 L 4,15 L 4,11 L 1,11 Z"); talk.ToolTip = "Chat"; System.Windows.Automation.AutomationProperties.SetName(talk, "Chat"); Grid tg0 = new Grid(); UIElement ti = talk.Face.Child; talk.Face.Child = null; tg0.Children.Add(ti); talkDot = new Ellipse { Width = 8, Height = 8, Fill = Paint.TealUp, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Top, Margin = new Thickness(0, 7, 7, 0), Visibility = Visibility.Collapsed }; tg0.Children.Add(talkDot); talk.Face.Child = tg0; talk.Click += delegate { Show_(!wide); }; win.Children.Add(talk);
			Plate gear = IconBtn("M 8,1 L 8,3 M 8,13 L 8,15 M 1,8 L 3,8 M 13,8 L 15,8 M 3,3 L 4.4,4.4 M 11.6,11.6 L 13,13 M 13,3 L 11.6,4.4 M 4.4,11.6 L 3,13 M 8,4.8 A 3.2,3.2 0 1 0 8.01,4.8 Z"); gear.Click += delegate { Settings(); }; System.Windows.Automation.AutomationProperties.SetName(gear, "Settings"); gearBtn = gear; win.Children.Add(gear);
			Plate mi = IconBtn("M 0,0 L 11,0"), x = IconBtn("M 0,0 L 10,10 M 10,0 L 0,10"); mi.ToolTip = "Minimise"; mi.Click += delegate { Lower(); }; perch = new Perch(this, "Open the launcher"); StateChanged += delegate { if (WindowState == WindowState.Minimized && patching) Dispatcher.BeginInvoke((Action)Lower); }; x.Click += delegate { Close(); }; win.Children.Add(mi); win.Children.Add(x);
			LinearGradientBrush ln = new LinearGradientBrush(); ln.StartPoint = new Point(0, 0); ln.EndPoint = new Point(1, 0); ln.GradientStops.Add(new GradientStop(Paint.A(0.0, 0xC8AA6E).Color, 0)); ln.GradientStops.Add(new GradientStop(Paint.C(0xC8AA6E), 0.5)); ln.GradientStops.Add(new GradientStop(Paint.A(0.0, 0xC8AA6E).Color, 1)); ln.Freeze(); Border line = new Border { Background = ln, Effect = Paint.Shadow(8, 0, 0.6, 0xC8AA6E) }; Grid.SetRow(line, 1); Grid.SetColumnSpan(line, 2); root.Children.Add(line);
			Grid.SetRow(pages, 2); root.Children.Add(pages);
			page.Add(PlayPage()); page.Add(ClassesPage()); page.Add(ItemsPage()); foreach (FrameworkElement p in page) { p.Visibility = Visibility.Collapsed; pages.Children.Add(p); }
			social = new Social(to, Serif, () => acct.Token, Origin, i => Pic(ClassIcon(Origin(i))), Where_) { SignIn = delegate { SignIn(null); }, Help = delegate { Together(pals); }, Changed = Talked, Shown = wide, Visibility = wide ? Visibility.Visible : Visibility.Collapsed }; Grid.SetRow(social, 2); if (over) { social.HorizontalAlignment = HorizontalAlignment.Right; social.Background = Paint.A(0.96, 0x081620); Grid.SetZIndex(social, 5); } else Grid.SetColumn(social, 1); root.Children.Add(social); Talked();
			try { mine = Sha(System.Windows.Forms.Application.ExecutablePath); } catch (Exception) { }
			Closing += delegate (object o, System.ComponentModel.CancelEventArgs e) { if (!making) return; if (MessageBox.Show(this, "Your game files are still being made. If you close the launcher now, this stops and begins again from the start next time.\n\nClose it anyway?", Title, MessageBoxButton.YesNo, MessageBoxImage.Warning) != MessageBoxResult.Yes) { e.Cancel = true; return; } try { Process.Start(new ProcessStartInfo("taskkill", "/T /F /PID " + maker) { UseShellExecute = false, CreateNoWindow = true }); } catch (Exception) { } };
			PreviewKeyDown += delegate (object se, KeyEventArgs ev) { if (ev.Key == Key.Escape && social.IsKeyboardFocusWithin && social.Back()) { ev.Handled = true; return; } if (ev.Key == Key.Escape && at == 0 && drawer.Cur != home) { drawer.Leave(drawer.Cur); ev.Handled = true; } };
			Closed += delegate { drawer.Flush(); perch.Drop(); Thread bye = new Thread(social.Stop) { IsBackground = true }; bye.Start(); bye.Join(900); };
			SizeChanged += delegate { Clock.Wake(); }; StateChanged += delegate { if (WindowState == WindowState.Minimized) Clock.Stop(); else Clock.Start(); };
			Loaded += delegate { Clock.Start(); Swap(to); if (Environment.GetEnvironmentVariable("RDSE_RESTARTED") == "1" && Behind()) skip = Waiting();   Next(); LoadNotes(); if (DsHome.Flag("autocheck", true)) Updates(false); Go(0); StartPad(); Here(); After(); Dress(); social.Start(); StateChanged += delegate { social.Look(); }; if (Environment.GetEnvironmentVariable("RDSE_NOTE") == "reset") { news.Text = "The game settings are back to normal."; Environment.SetEnvironmentVariable("RDSE_NOTE", null); } };
			Clock.Beat += dt => { if (tabs.Count > at && tabs[at].ActualWidth > 0) { Point o = tabs[at].TranslatePoint(new Point(0, 0), (UIElement)mark.Parent); mark.Margin = new Thickness(o.X + 18, 0, 0, 0); mark.Width = tabs[at].ActualWidth - 36; } };
		}

		void StartPad()
		{
			pad = new Pad(this);
			pad.Default = delegate { Control c = firstOf.Length > at ? firstOf[at] : null; if (c != null) c.Focus(); };
			pad.Back = delegate { if (social.IsKeyboardFocusWithin && social.Back()) return; if (at == 0 && drawer.Cur != home) drawer.Leave(drawer.Cur); else Go(0); };
			pad.Start = delegate { if (at == 0) Play(); };
			pad.Bump = d => { int n = at + d; if (n < 0) n = tabs.Count - 1; if (n >= tabs.Count) n = 0; Go(n); };
		}
		void Show_(bool on)
		{
			if (on != wide) { wide = social.Shown = on; social.Visibility = on ? Visibility.Visible : Visibility.Collapsed; if (!over) { DsHome.SetFlag("chat", on); double w = Main_ + (on ? Social.Wide : 0), l = Left - (w - Width) / 2; Rect a = SystemParameters.WorkArea; Width = w; if (WindowState == WindowState.Normal) Left = Math.Max(a.Left, Math.Min(a.Right - w, l)); } }
			if (on) social.Look(); Talked();
		}
		void Talked() { if (social == null) return; if (pals != null) pals.Text = social.Friends.ToString(); talkDot.Visibility = social.News > 0 && !wide ? Visibility.Visible : Visibility.Collapsed; foreach (UIElement e in ((Grid)talk.Face.Child).Children) { WpfPath p = e as WpfPath; if (p != null) p.Stroke = wide ? Paint.Teal : Paint.Dim; } }
		void Dress()
		{
			Action go = delegate
			{
				Hero h = acct.Current; Dictionary<string, object> f = null; if (h != null && h.Has) f = new Dictionary<string, object> { { "hero", h.Name ?? "" }, { "cls", h.Nr }, { "level", h.Level }, { "souls", h.Souls }, { "stat", h.Stat }, { "soul", h.Soul }, { "cycle", h.Cycle }, { "place", h.Map ?? "" } };
				ThreadPool.QueueUserWorkItem(delegate { bool p = Playing(); string s = p + new JavaScriptSerializer().Serialize(f); if (s == wore) return; wore = s; social.Wear(f, p); });
			};
			string was = ""; DispatcherTimer t = new DispatcherTimer { Interval = TimeSpan.FromSeconds(20) }; t.Tick += delegate { Hero h = acct.Current; string q = SaveOf(acct.Sel), now = q; try { now += File.GetLastWriteTimeUtc(q).Ticks; } catch (Exception) { } if (h != null && now != was) { was = now; ReadSave(h, q); } go(); }; t.Start(); go();
		}
		static string Space(string s) { return string.Join("\u2009", s.ToCharArray()); }
		internal static void LoadFonts()
		{
			if (Serif != null) return;
			try { string dir = IOPath.Combine(IOPath.GetTempPath(), "rdse_fonts"); Directory.CreateDirectory(dir); string fp = IOPath.Combine(dir, "cinzel.ttf"); if (!File.Exists(fp)) { using (Stream st = System.Reflection.Assembly.GetExecutingAssembly().GetManifestResourceStream("cinzel.ttf")) { if (st != null) using (FileStream o = File.Create(fp)) st.CopyTo(o); } } Serif = new FontFamily(new Uri("file:///" + dir.Replace('\\', '/') + "/"), "./#Cinzel"); }
			catch (Exception) { }
			if (Serif == null) Serif = new FontFamily("Constantia, Georgia");
		}
		Plate IconBtn(string d) { Plate p = new Plate { Width = 40, Height = 40, Rest = Brushes.Transparent, Over = Paint.Inner, Edge = Brushes.Transparent, VerticalAlignment = VerticalAlignment.Center }; p.Face.Child = new WpfPath { Data = Geometry.Parse(d), Stroke = Paint.Dim, StrokeThickness = 1.4, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center }; return p; }
		void Go(int n) { at = n; for (int i = 0; i < page.Count; ++i) page[i].Visibility = i == n ? Visibility.Visible : Visibility.Collapsed; for (int i = 0; i < tabs.Count; ++i) ((TextBlock)tabs[i].Face.Child).Foreground = i == n ? Paint.Teal : Paint.Dim; Control c = firstOf.Length > n ? firstOf[n] : null; if (c != null) Dispatcher.BeginInvoke(DispatcherPriority.Input, (Action)delegate { try { c.Focus(); } catch (Exception) { } }); }

		void Backdrop(Grid root)
		{
			root.Background = Paint.B(0x05101A);
			Grid d = new Grid { IsHitTestVisible = false, ClipToBounds = true }; Grid.SetRowSpan(d, 10); Grid.SetColumnSpan(d, 10);

			string bgp = IOPath.Combine(to, "bg.png"); bool hero = false;
			if (File.Exists(bgp)) { try { BitmapImage bi = new BitmapImage(); bi.BeginInit(); bi.CacheOption = BitmapCacheOption.OnLoad; bi.UriSource = new Uri(bgp); bi.DecodePixelWidth = 2400; bi.EndInit(); bi.Freeze(); Image im = new Image { Source = bi, Stretch = Stretch.UniformToFill, VerticalAlignment = VerticalAlignment.Center, HorizontalAlignment = HorizontalAlignment.Center }; RenderOptions.SetBitmapScalingMode(im, BitmapScalingMode.Fant); d.Children.Add(im); hero = true; } catch (Exception) { } }
			if (!hero) { LinearGradientBrush g0 = new LinearGradientBrush { StartPoint = new Point(0.15, 0), EndPoint = new Point(0.85, 1) }; g0.GradientStops.Add(new GradientStop(Paint.C(0x0C1E2B), 0)); g0.GradientStops.Add(new GradientStop(Paint.C(0x05101A), 1)); g0.Freeze(); d.Children.Add(new Rectangle { Fill = g0 }); }

			LinearGradientBrush vert = new LinearGradientBrush { StartPoint = new Point(0, 0), EndPoint = new Point(0, 1) }; vert.GradientStops.Add(new GradientStop(Color.FromArgb(140, 6, 17, 27), 0)); vert.GradientStops.Add(new GradientStop(Color.FromArgb(20, 6, 16, 24), 0.4)); vert.GradientStops.Add(new GradientStop(Color.FromArgb(55, 5, 14, 22), 0.72)); vert.GradientStops.Add(new GradientStop(Color.FromArgb(175, 3, 10, 16), 1)); vert.Freeze(); d.Children.Add(new Rectangle { Fill = vert });
			LinearGradientBrush side = new LinearGradientBrush { StartPoint = new Point(0, 0), EndPoint = new Point(1, 0) }; side.GradientStops.Add(new GradientStop(Color.FromArgb(150, 6, 16, 24), 0)); side.GradientStops.Add(new GradientStop(Color.FromArgb(30, 6, 16, 24), 0.3)); side.GradientStops.Add(new GradientStop(Color.FromArgb(0, 6, 16, 24), 0.55)); side.Freeze(); d.Children.Add(new Rectangle { Fill = side });
			d.Children.Add(new Rectangle { Fill = Paint.A(0.07, 0x0B2A33) });
			RadialGradientBrush glow = new RadialGradientBrush(Color.FromArgb(50, 31, 182, 200), Color.FromArgb(0, 31, 182, 200)); glow.Freeze(); d.Children.Add(new Ellipse { Width = 1200, Height = 760, Fill = glow, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(0, 0, 0, -300) });
			RadialGradientBrush vg = new RadialGradientBrush { GradientOrigin = new Point(0.5, 0.44), Center = new Point(0.5, 0.44), RadiusX = 0.85, RadiusY = 0.95 }; vg.GradientStops.Add(new GradientStop(Color.FromArgb(0, 0, 0, 0), 0.55)); vg.GradientStops.Add(new GradientStop(Color.FromArgb(120, 2, 6, 10), 1)); vg.Freeze(); d.Children.Add(new Rectangle { Fill = vg });
			root.Children.Add(d);
		}
		internal static FrameworkElement Logo()
		{
			try { Stream st = System.Reflection.Assembly.GetExecutingAssembly().GetManifestResourceStream("logo.png"); if (st != null) { BitmapImage bi = new BitmapImage(); bi.BeginInit(); bi.CacheOption = BitmapCacheOption.OnLoad; bi.StreamSource = st; bi.EndInit(); bi.Freeze(); Image img = new Image { Source = bi, Height = 50, Stretch = Stretch.Uniform, VerticalAlignment = VerticalAlignment.Center, HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(0, 2, 0, 0), Effect = Paint.Shadow(16, 0, 0.5, 0x2A5E86) }; RenderOptions.SetBitmapScalingMode(img, BitmapScalingMode.HighQuality); return img; } } catch (Exception) { }
			StackPanel p = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center, HorizontalAlignment = HorizontalAlignment.Left };
			Grid em = new Grid { Width = 40, Height = 40, Margin = new Thickness(0, 0, 12, 0) };
			em.Children.Add(new WpfPath { Data = Geometry.Parse("M 20,1 L 39,20 L 20,39 L 1,20 Z"), Fill = Paint.A(0.14, 0x1FB6C8) });
			em.Children.Add(new WpfPath { Data = Geometry.Parse("M 20,1 L 39,20 L 20,39 L 1,20 Z"), Stroke = Paint.Gold, StrokeThickness = 1.6 });
			em.Children.Add(new WpfPath { Data = Geometry.Parse("M 20,8 L 20,29 M 14.5,13 L 25.5,13 M 20,29 L 17,26 M 20,29 L 23,26"), Stroke = Paint.Gold, StrokeThickness = 1.6, StrokeStartLineCap = PenLineCap.Round, StrokeEndLineCap = PenLineCap.Round });
			p.Children.Add(em);
			StackPanel txt = new StackPanel { VerticalAlignment = VerticalAlignment.Center }; TextBlock a = Paint.T("RDSE", 21, Paint.Gold, true); a.FontFamily = new FontFamily("Georgia"); TextBlock bb = Paint.T("RUDE  DEMON\u2019S  SOULS  ENGINE", 8.5, Paint.GoldDim, true); bb.Margin = new Thickness(1, 0, 0, 0); txt.Children.Add(a); txt.Children.Add(bb); p.Children.Add(txt); return p;
		}

		FrameworkElement PlayPage()
		{
			Grid g = new Grid(); g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(320) }); g.ColumnDefinitions.Add(new ColumnDefinition());
			g.Children.Add(new Border { Background = Paint.A(0.46, 0x07131C), BorderBrush = Paint.A(0.5, 0x1F4A54), BorderThickness = new Thickness(0, 0, 1, 0) });
			StackPanel acts = new StackPanel { Margin = new Thickness(18, 36, 14, 12) }; TextBlock th = Head("TOOLS"); th.Margin = new Thickness(6, 0, 0, 12); acts.Children.Add(th);
			acts.Children.Add(CharCard("Patch notes", "WHAT'S CHANGED", "monumental", delegate { PatchNotes(); }));
			acts.Children.Add(CharCard("Report a bug", "CRASHES & LOGS", "patches", delegate { Report(); }));
			acts.Children.Add(CharCard("Back up saves", "KEEP YOUR SOULS", "maiden", delegate { Backup(); }));
			acts.Children.Add(CharCard("Request a feature", "YOUR IDEAS", "sagefeke", delegate { Features(); }));
			Grid r = new Grid { Margin = new Thickness(40, 40, 40, 26) }; Grid.SetColumn(r, 1); g.Children.Add(r); r.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto }); r.RowDefinitions.Add(new RowDefinition()); r.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
			StackPanel top = new StackPanel(); TextBlock a = Paint.T("DEMON'S SOULS", 34, Paint.Gold, true); a.FontFamily = Serif; TextBlock a2 = Paint.T("in Unreal  \u2014  Beta", 15, Paint.Dim); a2.Margin = new Thickness(2, 2, 0, 0); top.Children.Add(a); top.Children.Add(a2); news.Margin = new Thickness(2, 6, 0, 0); news.TextWrapping = TextWrapping.Wrap; top.Children.Add(news); r.Children.Add(top);
			Border seat = new Border { Margin = new Thickness(0, 16, 0, 0) }; Grid.SetRow(seat, 1); r.Children.Add(seat);
			Grid bottom = new Grid { Margin = new Thickness(0, 18, 0, 0) }; Grid.SetRow(bottom, 2); bottom.ColumnDefinitions.Add(new ColumnDefinition()); bottom.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
			StackPanel row = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
#if CLEAN
			Plate sup = Plate.Of("Support", 104); sup.Click += delegate { Open("https://www.paypal.com/donate/?hosted_button_id=2JPR9RPJXEZD8"); }; row.Children.Add(sup);
#endif
			Plate disc = Plate.Of("Join our Discord", 156); disc.Edge = Paint.Teal; disc.Margin = new Thickness(row.Children.Count > 0 ? 10 : 0, 0, 0, 0); disc.ToolTip = "Opens our Discord server in your browser"; disc.Click += delegate { Open("https://discord.gg/g7vnD5nKKJ"); }; row.Children.Add(disc);
			bottom.Children.Add(row);
			playBtns = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Center }; Grid.SetColumn(playBtns, 1); bottom.Children.Add(playBtns);
			Plate updBtn = new Plate { Width = 150, Height = 60, Rest = Paint.VGrad(0x10303A, 0x0C2630), Over = Paint.VGrad(0x16424C, 0x103840), Edge = Paint.Teal, Margin = new Thickness(0, 0, 14, 0) }; updBtn.Face.CornerRadius = new CornerRadius(4); updBtn.Face.BorderThickness = new Thickness(1);
			StackPanel ub = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center }; WpfPath dl = new WpfPath { Data = Geometry.Parse("M12,3 L12,13 M7.5,9.5 L12,14 L16.5,9.5 M5,18 L19,18"), Stroke = Paint.TealUp, StrokeThickness = 1.7, Width = 19, Height = 19, Stretch = Stretch.Uniform, StrokeStartLineCap = PenLineCap.Round, StrokeEndLineCap = PenLineCap.Round, StrokeLineJoin = PenLineJoin.Round }; TextBlock ut = Paint.T("Update", 15, Paint.TealUp, true); ut.Margin = new Thickness(10, 0, 0, 0); ut.VerticalAlignment = VerticalAlignment.Center; ub.Children.Add(dl); ub.Children.Add(ut); updBtn.Face.Child = ub; updBtn.Click += delegate { StartUpdate(); };
			playBtns.Children.Add(updBtn);
			play = new Hold("PLAY", 300, 60, 300, true) { Effect = Paint.Shadow(26, 0, 0.55, 0x1FB6C8), VerticalAlignment = VerticalAlignment.Center, Magnet = true, Asks = false }; play.Done += Play; play.Rest("PLAY", false); playBtns.Children.Add(play); firstOf[0] = play;

			patchGrow = new ScaleTransform(0.0001, 1); patchPanel = new Border { CornerRadius = new CornerRadius(5), Background = Paint.VGrad(0x0E2A33, 0x0A1E27), BorderBrush = Paint.Teal, BorderThickness = new Thickness(1), Padding = new Thickness(18, 11, 18, 12), Visibility = Visibility.Collapsed, Opacity = 0, RenderTransform = patchGrow, RenderTransformOrigin = new Point(1, 0.5), Effect = Paint.Shadow(18, 4, 0.5, 0x1FB6C8) }; Grid.SetColumnSpan(patchPanel, 2);
			StackPanel pp = new StackPanel(); DockPanel pd = new DockPanel(); Plate low = Plate.Of("To tray", 92); low.Margin = new Thickness(18, 0, 0, 0); low.VerticalAlignment = VerticalAlignment.Center; low.ToolTip = "It goes on beside the clock, with a small progress box"; low.Click += delegate { Lower(); }; DockPanel.SetDock(low, Dock.Right); pd.Children.Add(low); pd.Children.Add(pp); patchPanel.Child = pd;
			Grid l1 = new Grid(); l1.ColumnDefinitions.Add(new ColumnDefinition()); l1.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); patchHead = Paint.T("PATCHING", 15, Paint.Gold, true); patchHead.FontFamily = Serif; l1.Children.Add(patchHead); patchRate = Paint.T("", 13, Paint.TealUp, true); patchRate.HorizontalAlignment = HorizontalAlignment.Right; Grid.SetColumn(patchRate, 1); l1.Children.Add(patchRate); pp.Children.Add(l1);
			patchTrack = new Border { Height = 10, CornerRadius = new CornerRadius(5), Background = Paint.A(0.55, 0x08181F), Margin = new Thickness(0, 10, 0, 8), ClipToBounds = true }; Grid tg = new Grid(); patchTrack.Child = tg; patchFill = new Border { CornerRadius = new CornerRadius(5), Background = Paint.VGrad(0x5BE7EF, 0x1FB6C8), HorizontalAlignment = HorizontalAlignment.Left, Width = 0, Effect = Paint.Shadow(8, 0, 0.7, 0x1FB6C8) }; tg.Children.Add(patchFill); pp.Children.Add(patchTrack);
			Grid l2 = new Grid(); l2.ColumnDefinitions.Add(new ColumnDefinition()); l2.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); patchFile = Paint.T("", 12.5, Paint.Dim); patchFile.TextTrimming = TextTrimming.CharacterEllipsis; patchFile.Margin = new Thickness(0, 0, 14, 0); l2.Children.Add(patchFile); patchPct = Paint.T("", 12.5, Paint.Text, true); patchPct.HorizontalAlignment = HorizontalAlignment.Right; Grid.SetColumn(patchPct, 1); l2.Children.Add(patchPct); pp.Children.Add(l2);
			bottom.Children.Add(patchPanel);
			r.Children.Add(bottom);
			drawer = new Drawer(seat); Grid.SetColumnSpan(drawer, 2); g.Children.Add(drawer); g.Children.Add(acts); drawer.Lit = delegate (FrameworkElement f) { lit = f; }; drawer.Kick = delegate (FrameworkElement f, double v) { Spring k; if (f != null && kick.TryGetValue(f, out k)) k.V += v; };
			home = new Sheet(drawer, "Patch notes", cards["Patch notes"], true); drawer.Home = home; home.Open(); return g;
		}

		string SaveDir { get { return IOPath.Combine(to, "NexusUE", "Saved"); } }
		string SlotOf(Hero h) { if (string.IsNullOrEmpty(h.Slot)) h.Slot = "c" + Guid.NewGuid().ToString("N").Substring(0, 10); return IOPath.Combine(SaveDir, "ds_progress_" + h.Slot + ".json"); }
		string SaveOf(int i) { return i == acct.Sel ? IOPath.Combine(SaveDir, "ds_progress.json") : SlotOf(acct.Heroes[i]); }
		string Origin(int i) { object[] cl = List("classes"); return cl != null && i >= 0 && i < cl.Length ? Str(cl[i] as Dictionary<string, object>, "name") : ""; }
		Dictionary<string, string> words;
		string Where_(string map)
		{
			string m = (map ?? "").TrimEnd('0', '1', '2', '3', '4', '5', '6', '7', '8', '9'), v; string[] a = { "Boletaria", "Stonefang", "Latria", "Storms", "Valley" }, k = { "793D683D", "753D61F1", "773D6517", "763D6384", "743D605E" };
			if (m == "Nexus" || m == "NexusDeep") return "The Nexus"; if (m.StartsWith("Tutorial")) return "The beginning"; int i = Array.IndexOf(a, m); if (i < 0) return m;
			if (words == null) { words = new Dictionary<string, string>(); try { foreach (string l in File.ReadAllLines(IOPath.Combine(to, "NexusUE", "Content", "Ds", "Data", "words.txt"))) { int c = l.IndexOf('\t'); if (c == 8 && Array.IndexOf(k, l.Substring(0, 8)) >= 0) words[l.Substring(0, 8)] = l.Substring(9).Trim(); } } catch (Exception) { } }
			return words.TryGetValue(k[i], out v) && v != "" ? v : m;
		}
		void ReadSave(Hero h, string f)
		{
			h.Has = false; h.Place = h.When = "";
			try
			{
				if (!File.Exists(f)) { h.Cls = ""; h.Level = 0; h.Souls = 0; return; }
				string text; using (FileStream r = new FileStream(f, FileMode.Open, FileAccess.Read, FileShare.ReadWrite | FileShare.Delete)) using (StreamReader s = new StreamReader(r, true)) text = s.ReadToEnd();
				Dictionary<string, object> d = new JavaScriptSerializer { MaxJsonLength = 64 << 20 }.DeserializeObject(text) as Dictionary<string, object>; if (d == null) return;
				int sum = 0, v; foreach (string s in Str(d, "stat").Split(',')) if (int.TryParse(s.Trim(), out v)) sum += v; string n = Str(d, "name").Trim(); if (n != "") h.Name = n;
				h.Nr = Num(d, "class"); h.Cls = Origin(h.Nr); h.Map = Str(d, "map"); h.Cycle = Num(d, "clears"); object sf; h.Soul = d.TryGetValue("soulform", out sf) && sf is bool && (bool)sf; h.Stat = Str(d, "stat").Split(',').Select(x => { int z; return int.TryParse(x.Trim(), out z) ? z : 1; }).ToArray(); h.Level = Math.Max(1, sum - 80); h.Souls = d.ContainsKey("souls") ? Convert.ToInt64(d["souls"]) : 0; h.Place = Where_(Str(d, "map")); h.When = File.GetLastWriteTime(f).ToString("g"); h.Has = true;
			}
			catch (Exception) { }
		}
		void Look()
		{
			try { if (Directory.Exists(SaveDir)) foreach (string f in Directory.GetFiles(SaveDir, "ds_progress_c*.json")) { string s = IOPath.GetFileNameWithoutExtension(f).Substring("ds_progress_".Length); if (s.Length == 11 && acct.Heroes.FindIndex(x => x.Slot == s) < 0) acct.Heroes.Add(new Hero { Slot = s }); } } catch (Exception) { }
			for (int i = 0; i < acct.Heroes.Count; ++i) ReadSave(acct.Heroes[i], SaveOf(i));
		}
		static void Lay(string from, string at)
		{
			string part = at + ".part"; File.Copy(from, part, true); byte[] a = File.ReadAllBytes(from), b = File.ReadAllBytes(part); bool same = a.Length == b.Length; for (int i = 0; same && i < a.Length; ++i) same = a[i] == b[i]; if (!same) { File.Delete(part); throw new IOException("the save could not be copied whole"); }
			if (File.Exists(at)) { string old = at + ".before"; if (File.Exists(old)) File.Delete(old); File.Move(at, old); } File.Move(part, at);
		}
		string Choose(int n)
		{
			if (n == acct.Sel || n < 0 || n >= acct.Heroes.Count) return ""; if (Playing()) return "Close the game first, then change the character.";
			string act = IOPath.Combine(SaveDir, "ds_progress.json"), mine_ = SlotOf(acct.Heroes[acct.Sel]), next = SlotOf(acct.Heroes[n]); bool kept = false;
			try
			{
				Directory.CreateDirectory(SaveDir); if (File.Exists(act)) { Lay(act, mine_); kept = true; }
				if (File.Exists(next)) Lay(next, act); else if (kept) File.Delete(act); acct.Sel = n; acct.Save(to); return "";
			}
			catch (Exception e) { try { if (kept) Lay(mine_, act); } catch (Exception) { } return "The character could not be changed: " + e.Message; }
		}

		FrameworkElement ProfileChip()
		{
			Border host = new Border { VerticalAlignment = VerticalAlignment.Center, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 0, 14, 0) }; me = host;
			Action build = null;
			build = delegate
			{
				Hero h = acct.Current;
				StackPanel rowp = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
				rowp.Children.Add(SoulsPill(h != null ? h.Souls : 0));

				Plate fr = new Plate { Height = 28, Rest = Paint.VGrad(0x12303A, 0x0C2027), Over = Paint.VGrad(0x184650, 0x103840), Edge = Paint.Line, Margin = new Thickness(0, 0, 4, 0), VerticalAlignment = VerticalAlignment.Center }; fr.Face.CornerRadius = new CornerRadius(4); fr.Face.Padding = new Thickness(9, 0, 10, 0); System.Windows.Automation.AutomationProperties.SetName(fr, "Friends");
				StackPanel frow = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
				WpfPath pp = new WpfPath { Data = Geometry.Parse("M6,7 A2.4,2.4 0 1 0 6,6.99 M1.5,14 C1.5,10.5 3.3,9.5 6,9.5 C8.7,9.5 10.5,10.5 10.5,14 M12,7 A2,2 0 1 0 12,6.99 M11,9.6 C13.4,9.7 15,10.8 15,14"), Stroke = Paint.Dim, StrokeThickness = 1.3, Width = 18, Height = 15, Stretch = Stretch.Uniform, VerticalAlignment = VerticalAlignment.Center, StrokeLineJoin = PenLineJoin.Round };
				TextBlock fc = pals = Paint.T(social == null ? "0" : social.Friends.ToString(), 13, Paint.Text, true); fc.Margin = new Thickness(7, 0, 0, 0); fc.VerticalAlignment = VerticalAlignment.Center;
				frow.Children.Add(pp); frow.Children.Add(fc); fr.Face.Child = frow; fr.Click += delegate { Show_(true); social.Go(1); }; fr.ToolTip = "Friends"; rowp.Children.Add(fr);

				Plate nameBtn = new Plate { Rest = Brushes.Transparent, Over = Paint.A(0.05, 0xFFFFFF), Edge = Brushes.Transparent, VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(4, 0, 6, 0) }; nameBtn.Face.CornerRadius = new CornerRadius(4); nameBtn.Face.Padding = new Thickness(8, 4, 8, 4); System.Windows.Automation.AutomationProperties.SetName(nameBtn, "Your account");
				StackPanel nm = new StackPanel();
				StackPanel nmrow = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right };
				TextBlock nt = Paint.T(acct.Name, 15, Paint.Text, true); nt.FontWeight = FontWeights.Bold; nt.TextWrapping = TextWrapping.NoWrap; nt.TextTrimming = TextTrimming.CharacterEllipsis; nt.MaxWidth = 150; nt.VerticalAlignment = VerticalAlignment.Center; nmrow.Children.Add(nt);
				nmrow.Children.Add(new WpfPath { Data = Geometry.Parse("M0,0 L5,5 L10,0"), Stroke = Paint.Gold, StrokeThickness = 1.6, Margin = new Thickness(7, 2, 0, 0), Width = 9, Height = 5, Stretch = Stretch.Uniform, VerticalAlignment = VerticalAlignment.Center });
				nm.Children.Add(nmrow);
				StackPanel onl = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 1, 0, 0) };
				onl.Children.Add(new Ellipse { Width = 7, Height = 7, Fill = Paint.Lime, VerticalAlignment = VerticalAlignment.Center, Effect = Paint.Shadow(6, 0, 0.9, 0x4FD38A) });
				string sub = h != null && h.Has ? h.Name + (h.Cls != "" ? "  \u00b7  " + h.Cls : "") : "No save yet  \u00b7  " + (acct.Online ? "Online" : "Offline");
				TextBlock os = Paint.T(sub, 11.5, Paint.Dim); os.TextWrapping = TextWrapping.NoWrap; os.TextTrimming = TextTrimming.CharacterEllipsis; os.MaxWidth = 178; os.Margin = new Thickness(6, 0, 0, 0); os.VerticalAlignment = VerticalAlignment.Center; onl.Children.Add(os);
				nm.Children.Add(onl); nameBtn.Face.Child = nm; nameBtn.Click += delegate { CharMenu(); }; rowp.Children.Add(nameBtn);
				rowp.Children.Add(Avatar(h, h != null ? h.Level : 0, 42));
				host.Child = rowp;
			};
			who = delegate { Look(); build(); }; who();
			return host;
		}
		FrameworkElement SoulsPill(long souls)
		{
			Border b = new Border { Background = Paint.VGrad(0x0E2A33, 0x0A1E27), BorderBrush = Paint.Teal, BorderThickness = new Thickness(1), Height = 28, VerticalAlignment = VerticalAlignment.Center, Padding = new Thickness(10, 0, 12, 0), Margin = new Thickness(0, 0, 8, 0), Effect = Paint.Shadow(8, 2, 0.4, 0x1FB6C8) };
			b.SizeChanged += delegate { b.Clip = Paint.Chamfer(b.ActualWidth, b.ActualHeight, 8); };
			StackPanel row = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
			WpfPath fl = new WpfPath { Data = Geometry.Parse("M8,0 C9.5,3 12,4 10.5,8 C13,7 12,12 8,15 C4,12 3,7 5.5,8 C4,4 6.5,3 8,0 Z"), Fill = Paint.TealUp, Width = 13, Height = 15, Stretch = Stretch.Uniform, VerticalAlignment = VerticalAlignment.Center };
			TextBlock t = Paint.T(souls.ToString("N0"), 13, Paint.TealUp, true); t.Margin = new Thickness(7, 0, 0, 0); t.VerticalAlignment = VerticalAlignment.Center;
			row.Children.Add(fl); row.Children.Add(t); b.Child = row; b.ToolTip = "Souls on " + (acct.Current != null ? acct.Current.Name : "this character"); return b;
		}
		FrameworkElement Avatar(Hero h, int level, double size)
		{
			double pad0 = Math.Round(size * 0.15), rad = size / 2 - pad0; Grid g = new Grid { Width = size, Height = size, VerticalAlignment = VerticalAlignment.Center };
			g.Children.Add(new Ellipse { Stroke = Paint.Teal, StrokeThickness = 2, Fill = Paint.VGrad(0x16343E, 0x0A1820), Effect = Paint.Shadow(10, 0, 0.6, 0x1FB6C8) });
			string ic = h != null && !string.IsNullOrEmpty(h.Icon) ? h.Icon : ClassIcon(h != null ? h.Cls : null);
			ImageSource src = Pic(ic);
			if (src != null) { Image im = new Image { Source = src, Stretch = Stretch.Uniform, Margin = new Thickness(pad0), Clip = new EllipseGeometry(new Point(rad, rad), rad, rad) }; RenderOptions.SetBitmapScalingMode(im, BitmapScalingMode.HighQuality); g.Children.Add(im); }
			else { TextBlock t = Paint.T(Initials(acct.Name), 17, Paint.Gold, true); t.FontFamily = Serif; t.HorizontalAlignment = HorizontalAlignment.Center; t.VerticalAlignment = VerticalAlignment.Center; g.Children.Add(t); }
			Border lb = new Border { Background = Paint.VGrad(0x5BE7EF, 0x127886), CornerRadius = new CornerRadius(8), Width = 22, Height = 16, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Bottom, Margin = new Thickness(0, 0, 0, -6), BorderBrush = Paint.B(0x06222A), BorderThickness = new Thickness(1.5) };
			TextBlock lv = Paint.T(level.ToString(), 10, Paint.B(0x04171C), true); lv.HorizontalAlignment = HorizontalAlignment.Center; lv.VerticalAlignment = VerticalAlignment.Center; lb.Child = lv; g.Children.Add(lb);
			return g;
		}
		ImageSource Pic(string iconRel)
		{
			if (string.IsNullOrEmpty(iconRel)) return null;
			try { string fp = IOPath.Combine(to, iconRel.Replace('/', '\\')); if (!File.Exists(fp)) return null; BitmapImage bi = new BitmapImage(); bi.BeginInit(); bi.CacheOption = BitmapCacheOption.OnLoad; bi.UriSource = new Uri(fp); bi.DecodePixelWidth = 128; bi.EndInit(); bi.Freeze(); return bi; }
			catch (Exception) { return null; }
		}
		string ClassIcon(string cls)
		{
			object[] cl = List("classes"); if (cl == null || cls == null) return "";
			foreach (object o in cl) { Dictionary<string, object> c = o as Dictionary<string, object>; if (c != null && string.Equals(Str(c, "name"), cls, StringComparison.OrdinalIgnoreCase)) return Str(c, "icon"); }
			return "";
		}
		Sheet Page(string title, FrameworkElement from) { Go(0); Sheet d = new Sheet(drawer, title, from, false); return d; }
		static StackPanel[] Split(Sheet d, double share)
		{
			Grid g = new Grid(); g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(share, GridUnitType.Star) }); g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(45) }); g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1 - share, GridUnitType.Star) });
			StackPanel l = new StackPanel(), r = new StackPanel(); Border line = new Border { Width = 1, Background = Paint.A(0.5, 0x1F4A54), HorizontalAlignment = HorizontalAlignment.Center }; Grid.SetColumn(line, 1); Grid.SetColumn(r, 2); g.Children.Add(l); g.Children.Add(line); g.Children.Add(r); d.Body.Children.Add(g); return new[] { l, r };
		}
		static TextBlock Wrap(string s, double size, Brush c) { TextBlock t = Paint.T(s, size, c); t.TextWrapping = TextWrapping.Wrap; t.LineHeight = Math.Round(size * 1.45); return t; }
		void Together(FrameworkElement from)
		{
			Sheet d = Page("Play with a friend", from); StackPanel[] c = Split(d, 0.5);
			c[0].Children.Add(Head("Find each other"));
			c[0].Children.Add(Bullet("In the game, open Settings, then Network, and choose your region."));
			c[0].Children.Add(Bullet("Type the same password as your friend and switch Password Requirement on. Then only the two of you find each other, whatever your levels."));
			c[0].Children.Add(Bullet("Meet in the same part of a level. One of you, in soul form, lays a sign with the Blue Eye Stone. The other, in body form, touches it."));
			c[1].Children.Add(Head("Good to know"));
			c[1].Children.Add(Bullet("The Friends tab on the right shows who is playing and where. The small bubble there opens a private chat."));
			c[1].Children.Add(Bullet("Stand within 1 metre of each other, open your inventory and choose Trade to swap up to five things."));
			c[1].Children.Add(Bullet("Bring down the demon together, and the helper wakes up in their own body again."));
			d.Open();
		}
		void CharMenu()
		{
			who(); Sheet d = Page("Your account", me); StackPanel[] c = Split(d, 0.42);
			bool signed = !string.IsNullOrEmpty(acct.Token); c[0].Children.Add(Paint.T("USERNAME", 11.5, Paint.Gold, true)); TextBox nameBox; c[0].Children.Add(Gate.Box(out nameBox)); nameBox.Text = acct.Name; nameBox.IsReadOnly = !signed; System.Windows.Automation.AutomationProperties.SetName(nameBox, "Username"); TextBlock said = Wrap(signed ? "Nobody else can have the same name." : "Sign in to choose your name.", 12.5, Paint.Dim);
			Plate keep = Plate.Of(signed ? "Change name" : "Sign in", 140); keep.HorizontalAlignment = HorizontalAlignment.Left; keep.Margin = new Thickness(0, 12, 0, 0); c[0].Children.Add(keep); c[0].Children.Add(Gap(said, 10));
			keep.Click += delegate
			{
				if (!signed) { SignIn(null); return; } string want = nameBox.Text.Trim(), tk = acct.Token; if (want == acct.Name) { said.Foreground = Paint.Dim; said.Text = "That is your name already."; return; } keep.IsEnabled = false;
				ThreadPool.QueueUserWorkItem(delegate { Dictionary<string, object> o; int k = AuthClient.Post("rename", new Dictionary<string, object> { { "name", want } }, tk, out o); Dispatcher.BeginInvoke((Action)delegate { keep.IsEnabled = true; said.Foreground = k == 200 ? Paint.Good : Paint.Bad; said.Text = k == 200 ? "Changed. This is the name you sign in with now." : AuthClient.Why(k, o); if (k == 200) Got(o); }); });
			};
			c[0].Children.Add(Gap(Wrap("Every character has its own save. Name, class, level and souls come straight from it.", 12.5, Paint.Dim), 14));
			c[1].Children.Add(Head("Characters")); StackPanel list = new StackPanel(); c[1].Children.Add(Gap(list, 8)); TextBlock told = Wrap("", 12.5, Paint.Teal); c[1].Children.Add(Gap(told, 8));
			Action fill = null;
			fill = delegate
			{
				list.Children.Clear();
				for (int i = 0; i < acct.Heroes.Count; ++i)
				{
					int n = i; Hero h = acct.Heroes[i]; bool s = i == acct.Sel;
					Plate row = new Plate { Rest = s ? Paint.VGrad(0x1A4651, 0x11333C) : Paint.VGrad(0x12242E, 0x0D1A23), Over = Paint.VGrad(0x215561, 0x143540), Edge = s ? Paint.Teal : Paint.Line, Margin = new Thickness(0, 0, 0, 8) }; row.Face.CornerRadius = new CornerRadius(4); row.Face.BorderThickness = new Thickness(s ? 2 : 1); row.Face.Padding = new Thickness(12, 8, 12, 8);
					Grid rg = new Grid(); rg.ColumnDefinitions.Add(new ColumnDefinition()); rg.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
					StackPanel li = new StackPanel(); TextBlock ln = Paint.T(h.Name, 15, Paint.Text, true); li.Children.Add(ln); string line = h.Has ? (h.Cls != "" ? h.Cls + "  \u00b7  " : "") + "Level " + h.Level + "  \u00b7  " + h.Souls.ToString("N0") + (h.Souls == 1 ? " soul" : " souls") : "No save yet  \u00b7  starts with New Game"; li.Children.Add(Gap(Paint.T(line, 12.5, h.Has ? Paint.Text : Paint.Dim), 2)); if (h.Has) li.Children.Add(Gap(Paint.T((h.Place != "" ? h.Place + "  \u00b7  " : "") + "saved " + h.When, 11.5, Paint.Dim), 2)); rg.Children.Add(li);
					if (s) { TextBlock chk = Paint.T("SELECTED", 11, Paint.Teal, true); chk.VerticalAlignment = VerticalAlignment.Center; Grid.SetColumn(chk, 1); rg.Children.Add(chk); }
					if (!s && !h.Has) { TextBlock rm = Paint.T("REMOVE", 11, Paint.Dim, true); rm.VerticalAlignment = VerticalAlignment.Center; rm.Cursor = System.Windows.Input.Cursors.Hand; rm.Background = Brushes.Transparent; rm.Padding = new Thickness(10, 6, 4, 6); rm.PreviewMouseLeftButtonDown += delegate (object o, System.Windows.Input.MouseButtonEventArgs e) { e.Handled = true; if (File.Exists(SaveOf(n))) return; acct.Heroes.RemoveAt(n); if (acct.Sel > n) --acct.Sel; acct.Save(to); who(); fill(); }; Grid.SetColumn(rm, 1); rg.Children.Add(rm); }
					row.Face.Child = rg; row.Click += delegate { string err = Choose(n); told.Foreground = err != "" ? Paint.Gold : Paint.Teal; told.Text = err != "" ? err : acct.Current.Name + (File.Exists(SaveOf(acct.Sel)) ? " is selected. PLAY goes on with this save." : " is selected. Press PLAY and choose New Game. Your other characters keep their save."); who(); fill(); }; list.Children.Add(row);
				}
				Plate add = new Plate { Rest = Paint.VGrad(0x12303A, 0x0C2027), Over = Paint.VGrad(0x184650, 0x103840), Edge = Paint.Line, Height = 40, Margin = new Thickness(0, 2, 0, 0) }; add.Face.CornerRadius = new CornerRadius(4); TextBlock at = Paint.T("\u002B  Add character", 14, Paint.TealUp, true); at.HorizontalAlignment = HorizontalAlignment.Center; at.VerticalAlignment = VerticalAlignment.Center; add.Face.Child = at; add.Click += delegate { Hero nh = new Hero(); nh.Name = "Character " + (acct.Heroes.Count + 1); acct.Heroes.Add(nh); string err = Choose(acct.Heroes.Count - 1); if (err != "") acct.Heroes.Remove(nh); told.Foreground = err != "" ? Paint.Gold : Paint.Teal; told.Text = err != "" ? err : "Press PLAY and choose New Game. Your other characters keep their save."; acct.Save(to); who(); fill(); }; list.Children.Add(add);
			};
			fill();
			d.Open();
		}

		Plate SidebarBtn(string label, string iconPath, Action onClick)
		{
			Plate p = new Plate { Height = 48, Rest = Brushes.Transparent, Over = Paint.A(0.06, 0xFFFFFF), Edge = Brushes.Transparent, Margin = new Thickness(0, 2, 0, 2) };
			p.Face.CornerRadius = new CornerRadius(4); p.Face.Padding = new Thickness(14, 0, 10, 0);
			StackPanel row = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center };
			WpfPath ic = new WpfPath { Data = Geometry.Parse(iconPath), Stroke = Paint.Gold, StrokeThickness = 1.5, Width = 22, Height = 22, Stretch = Stretch.Uniform, VerticalAlignment = VerticalAlignment.Center, StrokeLineJoin = PenLineJoin.Round };
			TextBlock t = Paint.T(label, 14.5, Paint.Text); t.VerticalAlignment = VerticalAlignment.Center; t.Margin = new Thickness(14, 0, 0, 0);
			row.Children.Add(ic); row.Children.Add(t); p.Face.Child = row; p.Click += delegate { onClick(); }; return p;
		}
		FrameworkElement Bullet(string s) { Grid g = new Grid { Margin = new Thickness(0, 7, 0, 0) }; g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(18) }); g.ColumnDefinitions.Add(new ColumnDefinition()); g.Children.Add(new Ellipse { Width = 6, Height = 6, Fill = Paint.Teal, VerticalAlignment = VerticalAlignment.Top, Margin = new Thickness(0, 7, 0, 0), HorizontalAlignment = HorizontalAlignment.Left }); TextBlock t = Paint.T(s, 14, Paint.Text); t.TextWrapping = TextWrapping.Wrap; t.LineHeight = 20; Grid.SetColumn(t, 1); g.Children.Add(t); return g; }

		FrameworkElement CharCard(string label, string sub, string img, Action onClick)
		{
			double W = 288, H = 110;
			Plate p = new Plate { Width = W, Height = H, Rest = Brushes.Transparent, Over = Brushes.Transparent, Edge = Paint.Line, Margin = new Thickness(0, 0, 0, 13), HorizontalAlignment = HorizontalAlignment.Left, Effect = Paint.Shadow(14, 4, 0.5) };
			p.Face.CornerRadius = new CornerRadius(5); p.Face.BorderThickness = new Thickness(1); p.RenderTransformOrigin = new Point(0.5, 0.5); TranslateTransform push = new TranslateTransform(); Spring kk0 = new Spring(260, 20); TransformGroup tg = new TransformGroup(); tg.Children.Add(new SkewTransform(-8, 0)); tg.Children.Add(push); p.RenderTransform = tg; cards[label] = p; kick[p] = kk0; System.Windows.Automation.AutomationProperties.SetName(p, label);
			Grid host = new Grid { ClipToBounds = true };
			ScaleTransform zoom = new ScaleTransform(1.06, 1.06) { CenterX = W / 2, CenterY = H / 2 };
			Border pic = new Border { RenderTransform = zoom };
			string fp = IOPath.Combine(to, "cards", img + ".png"); bool has = false;
			if (File.Exists(fp)) { try { BitmapImage bi = new BitmapImage(); bi.BeginInit(); bi.CacheOption = BitmapCacheOption.OnLoad; bi.UriSource = new Uri(fp); bi.DecodePixelWidth = 640; bi.EndInit(); bi.Freeze(); pic.Background = new ImageBrush(bi) { Stretch = Stretch.UniformToFill, AlignmentX = AlignmentX.Right, AlignmentY = AlignmentY.Center }; has = true; } catch (Exception) { } }
			if (!has) pic.Background = Paint.VGrad(0x163742, 0x0E2630);
			host.Children.Add(pic);
			LinearGradientBrush ov = new LinearGradientBrush(); ov.StartPoint = new Point(0, 0); ov.EndPoint = new Point(1, 0); ov.GradientStops.Add(new GradientStop(Paint.C(0x05101A), 0)); ov.GradientStops.Add(new GradientStop(Color.FromArgb(205, 5, 16, 26), 0.44)); ov.GradientStops.Add(new GradientStop(Color.FromArgb(36, 5, 16, 26), 1)); ov.Freeze();
			host.Children.Add(new Border { Background = ov });
			StackPanel lab = new StackPanel { VerticalAlignment = VerticalAlignment.Bottom, HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(16, 0, 0, 13) };
			if (sub != "") { TextBlock st = Paint.T(sub, 10.5, Paint.Teal, true); st.Margin = new Thickness(0, 0, 0, 2); lab.Children.Add(st); }
			TextBlock lt = Paint.T(label, 18, Paint.Text, true); lt.FontFamily = Serif; lab.Children.Add(lt);
			host.Children.Add(lab);

			TranslateTransform chm = new TranslateTransform(-6, 0);
			WpfPath chev = new WpfPath { Data = Geometry.Parse("M0,0 L7,7 L0,14"), Stroke = Paint.TealUp, StrokeThickness = 2.4, StrokeLineJoin = PenLineJoin.Round, StrokeStartLineCap = PenLineCap.Round, StrokeEndLineCap = PenLineCap.Round, Width = 11, Height = 18, Stretch = Stretch.Uniform, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 16, 0), Opacity = 0, Effect = Paint.Shadow(8, 0, 0.95, 0x1FB6C8), RenderTransform = chm };
			host.Children.Add(chev);
			p.Face.Child = host; p.Click += delegate { onClick(); };
						Action<double> beat = delegate (double dt) { kk0.Step(dt); push.X = kk0.X; bool on = p.IsMouseOver || p.IsKeyboardFocusWithin || lit == p; double tgt = p.IsMouseOver ? 1.18 : 1.055; if (Math.Abs(tgt - zoom.ScaleX) > 0.0008 || Math.Abs((on ? 1.0 : 0.0) - chev.Opacity) > 0.004) Clock.Wake(0.25); double k = Math.Min(1, dt * 6); double z = zoom.ScaleX + (tgt - zoom.ScaleX) * k; zoom.ScaleX = zoom.ScaleY = z; p.Face.BorderBrush = on ? Paint.Teal : Paint.Line; double kk = Math.Min(1, dt * 10); chev.Opacity += ((on ? 1.0 : 0.0) - chev.Opacity) * kk; chm.X += ((on ? 0.0 : -6.0) - chm.X) * kk; };
			Clock.Beat += beat; beat(0);
			return p;
		}

		void PatchNotes() { Go(0); home.Open(); }

		void Settings()
		{
			Sheet d = Page("Settings", gearBtn); StackPanel[] c = Split(d, 0.5);
			c[0].Children.Add(Head("Updates"));
			Squash a = new Squash("Check for updates at the start", DsHome.Flag("autocheck", true)) { Margin = new Thickness(0, 12, 0, 0) }; a.Checked += delegate { DsHome.SetFlag("autocheck", true); }; a.Unchecked += delegate { DsHome.SetFlag("autocheck", false); }; c[0].Children.Add(a);
			Squash b = new Squash("Install updates automatically", DsHome.Flag("autoupdate", false)) { Margin = new Thickness(0, 12, 0, 0) }; b.Checked += delegate { DsHome.SetFlag("autoupdate", true); }; b.Unchecked += delegate { DsHome.SetFlag("autoupdate", false); }; c[0].Children.Add(b);
			Plate chk = Plate.Of("Check now", 130); chk.HorizontalAlignment = HorizontalAlignment.Left; chk.Margin = new Thickness(0, 14, 0, 0); chk.Click += delegate { Updates(true); d.Close(); }; c[0].Children.Add(chk);
			c[0].Children.Add(Gap(Head("Account"), 22));
			bool signedIn = acct != null && !string.IsNullOrEmpty(acct.Token);
			c[0].Children.Add(Gap(Wrap(signedIn ? "Signed in as " + acct.Name + "." : "Not signed in. Updates are for signed-in players.", 13, signedIn ? Paint.Good : Paint.Dim), 6)); if (signedIn) c[0].Children.Add(Gap(Wrap("While you are signed in, the server sees your name, your version and whether the launcher or the game is open.", 12.5, Paint.Dim), 4));
			Plate si = Plate.Of(signedIn ? "Sign out" : "Sign in", 130); si.HorizontalAlignment = HorizontalAlignment.Left; si.Margin = new Thickness(0, 12, 0, 0);
			si.Click += delegate { if (signedIn) { acct.Token = ""; acct.Save(to); who(); social.Nudge(); d.Close(); } else SignIn(null); }; c[0].Children.Add(si);
			c[1].Children.Add(Head("Game files"));
			c[1].Children.Add(Gap(Wrap("Looks at every game file and makes only the missing or damaged ones again, out of your own game folder. Nothing is deleted and nothing is downloaded.", 13, Paint.Dim), 8));
			Plate rib = Plate.Of("Repair game files", 180); rib.HorizontalAlignment = HorizontalAlignment.Left; rib.Margin = new Thickness(0, 14, 0, 0); rib.Click += delegate { d.Close(); Reinstall(true, "", false); }; c[1].Children.Add(rib);
			c[1].Children.Add(Gap(Head("Game settings"), 22)); TextBlock rs = Wrap("For when the game no longer starts or the screen stays black after a change. All game settings go back to normal, then the launcher starts again. Your characters and saves stay.", 13, Paint.Dim); c[1].Children.Add(Gap(rs, 8));
			Plate res = Plate.Of("Reset game settings", 200); res.HorizontalAlignment = HorizontalAlignment.Left; res.Margin = new Thickness(0, 14, 0, 0); bool sure = false;
			res.Click += delegate
			{
				if (making || patching) { rs.Foreground = Paint.Gold; rs.Text = "Please wait until the update is finished."; return; } if (Playing()) { rs.Foreground = Paint.Gold; rs.Text = "The game is still running. Close it first."; return; }
				if (!sure) { sure = true; ((TextBlock)res.Face.Child).Text = "Press again to reset"; return; }
				string bad = ResetSettings(); if (bad != "") { rs.Foreground = Paint.Gold; rs.Text = "That did not work: " + bad; return; } Again("reset");
			}; c[1].Children.Add(res);
			c[1].Children.Add(Gap(Head("Update server"), 22)); string us = DsHome.Net("update.txt"); c[1].Children.Add(Gap(Wrap(us == "" ? "(not set)" : us, 13, Paint.Dim), 6)); c[1].Children.Add(Gap(Wrap("Secure connection. Sign-in, updates, reports and chat are encrypted and only ever go to our own addresses. Every update carries our signature, and anything else is refused.", 13, Paint.Good), 6));
			c[1].Children.Add(Gap(Wrap(DsHome.Engine + "  \u00b7  " + (DsHome.Version(to) == "" ? "V0.0.1" : DsHome.Version(to)), 12, Paint.Dim), 22));
			d.Open();
		}

		string LostList { get { return IOPath.Combine(to, "missing_game_files.txt"); } }
		List<string> StillLost(string game)
		{
			List<string> l = new List<string>();
			try { if (File.Exists(LostList)) foreach (string s in File.ReadAllLines(LostList)) if (s.Trim() != "" && s.IndexOf("..", StringComparison.Ordinal) < 0 && !File.Exists(IOPath.Combine(game, s.Trim().Replace('/', '\\')))) l.Add(s.Trim()); } catch (Exception) { }
			return l;
		}
		static string Elsewhere(string pick, string rel, string not)
		{
			List<string> l = new List<string>(); string r = rel.Replace('/', '\\'); global::DsPack.Game g = global::DsPack.Game.Find(pick); if (g != null) l.Add(IOPath.Combine(g.Root, r));
			for (string s = r; ; ) { l.Add(IOPath.Combine(pick, s)); int i = s.IndexOf('\\'); if (i < 0) break; s = s.Substring(i + 1); }
			foreach (string f in l) try { if (!string.Equals(IOPath.GetFullPath(f), IOPath.GetFullPath(not), StringComparison.OrdinalIgnoreCase) && File.Exists(f) && new FileInfo(f).Length > 0) return f; } catch (Exception) { }
			return null;
		}
		void Missing(string game, List<string> gone, bool repair)
		{
			if (perch.In) perch.Raise(); Sheet d = Page("Missing game files", cards["Report a bug"]); StackPanel[] c = Split(d, 0.5);
			c[0].Children.Add(Head(gone.Count == 1 ? "1 file is missing in your game folder" : gone.Count + " files are missing in your game folder")); c[0].Children.Add(Gap(Wrap(game, 12.5, Paint.Dim), 6));
			for (int i = 0; i < gone.Count && i < 8; ++i) c[0].Children.Add(Bullet(gone[i])); if (gone.Count > 8) c[0].Children.Add(Gap(Wrap("and " + (gone.Count - 8) + " more", 13, Paint.Dim), 8));
			c[1].Children.Add(Head("Bring them back")); c[1].Children.Add(Gap(Wrap("Choose a folder that still has them, for example another copy of your own game. Only the missing files are copied into the game folder on the left, then only the missing parts are made.", 13, Paint.Dim), 8));
			TextBlock msg = Wrap("", 13, Paint.Teal); Plate pick = Plate.Of("Choose folder", 190), other = Plate.Of("Use another game folder", 190), on = Plate.Of("Go on without them", 190); foreach (Plate b in new[] { pick, other, on }) { b.HorizontalAlignment = HorizontalAlignment.Left; b.Margin = new Thickness(0, 12, 0, 0); c[1].Children.Add(b); } c[1].Children.Add(Gap(msg, 14));
			pick.Click += delegate
			{
				string s = global::DsPack.Pick.Folder(new global::DsPack.Owner(this), "A folder that has the missing files", ""); if (s == null) return; pick.IsEnabled = other.IsEnabled = on.IsEnabled = false; msg.Foreground = Paint.Teal; msg.Text = "Looking for the files \u2026";
				ThreadPool.QueueUserWorkItem(delegate
				{
					int n = 0; string err = ""; List<string> left = new List<string>();
					foreach (string rel in gone)
					{
						string at = IOPath.Combine(game, rel.Replace('/', '\\')), f = Elsewhere(s, rel, at); if (f == null) { left.Add(rel); continue; }
						try { Directory.CreateDirectory(IOPath.GetDirectoryName(at)); File.Copy(f, at + ".part", true); if (File.Exists(at)) File.Delete(at + ".part"); else File.Move(at + ".part", at); ++n; } catch (Exception e) { left.Add(rel); err = e.Message; }
					}
					Dispatcher.BeginInvoke((Action)delegate
					{
						pick.IsEnabled = other.IsEnabled = on.IsEnabled = true; if (left.Count == 0) { d.Close(); Reinstall(repair, game, false); return; }
						msg.Foreground = Paint.Gold; msg.Text = (n > 0 ? n + " copied, " : "") + left.Count + (left.Count == 1 ? " file was" : " files were") + " not found there: " + left[0] + (left.Count > 1 ? " \u2026" : "") + (err != "" ? "  (" + err + ")" : "");
					});
				});
			};
			other.Click += delegate
			{
				string s = global::DsPack.Pick.Folder(new global::DsPack.Owner(this), "The folder with your game files", ""); if (s == null) return; global::DsPack.Game g = global::DsPack.Game.Find(s);
				if (g == null || g.Sorted) { msg.Foreground = Paint.Gold; msg.Text = "There is no game in that folder. It has \"levels\", \"scripts\" and \"sound\" side by side."; return; } d.Close(); Reinstall(repair, g.Root, false);
			};
			on.Click += delegate { d.Close(); Reinstall(repair, game, true); }; d.Open();
		}
		void Reinstall() { Reinstall(false, "", false); }
		void Reinstall(bool repair, string root, bool goOn)
		{
			if (patching) return;
			if (Playing()) { news.Text = "The game is still running. Close it first, then try again."; return; }
			string exe = IOPath.Combine(to, "Converter", "DsConvert.exe");
			if (!File.Exists(exe)) { news.Text = "The converter tools are not installed yet \u2014 run an update first."; return; }
			string game = root;
			if (game == "") try { string mv = IOPath.Combine(to, "NexusUE", "Content", "Ds", "moviedir.txt"); if (File.Exists(mv)) { string s = File.ReadAllText(mv).Trim().Replace('/', '\\').TrimEnd('\\'); if (s.EndsWith("\\movies", StringComparison.OrdinalIgnoreCase)) s = s.Substring(0, s.Length - "\\movies".Length); if (Directory.Exists(s)) game = s; } } catch (Exception) { }
			if (game == "")
			{
				using (System.Windows.Forms.FolderBrowserDialog fb = new System.Windows.Forms.FolderBrowserDialog { Description = "Choose your Demon's Souls game folder (the untouched dump, with \"levels\", \"scripts\" and so on side by side)." })
				{ if (fb.ShowDialog() != System.Windows.Forms.DialogResult.OK) return; game = fb.SelectedPath; }
			}
			if (!goOn) { List<string> l0 = StillLost(game); if (l0.Count > 0) { Missing(game, l0, repair); return; } }
			string gameF = game, outDir = IOPath.Combine(to, "NexusUE", "Content", "Clean"); Go(0); making = true; DateTime from = DateTime.UtcNow; Panel(repair ? "REPAIRING" : "REBUILDING", "Starting \u2026"); news.Text = repair ? "Every game file is looked at. Only what is missing or damaged is made again out of your own game folder." : "Your game files are being made out of your own game folder. You can minimise the launcher to the tray and do something else.";
			DispatcherTimer clock = new DispatcherTimer { Interval = TimeSpan.FromSeconds(1) }; double[] share = { 0 }; clock.Tick += delegate { double el = (DateTime.UtcNow - from).TotalSeconds; int m = (int)(el / 60); string gone = m < 1 ? "less than a minute so far" : m + (m == 1 ? " minute so far" : " minutes so far"), under = share[0] > 0.02 && share[0] < 0.97 ? "about " + global::DsPack.Tale.Span(el * (1 - share[0]) / share[0]) + " left" : gone; patchRate.Text = under; Run_("Making your game files", share[0], runPart, runText, char.ToUpperInvariant(under[0]) + under.Substring(1) + (Calm.Battery ? ". On battery this is much slower: plug in the charger." : ".")); }; clock.Start();
			ThreadPool.QueueUserWorkItem(delegate
			{
				string err = null, last = "", note = "", fail = ""; List<string> gone = new List<string>(); int[] back = { 0, 0 };
				try
				{
					Directory.CreateDirectory(outDir);
					ProcessStartInfo s = new ProcessStartInfo(exe, "-m ds_convert \"" + gameF.TrimEnd('\\') + "\" \"" + outDir + "\"" + (repair ? " repair" : "")) { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, WorkingDirectory = IOPath.GetDirectoryName(exe), StandardOutputEncoding = System.Text.Encoding.UTF8 };
					using (Process p = Process.Start(s))
					{
						maker = p.Id; bool told = false; DateTime[] shownAt = { DateTime.MinValue }; string l;
						while ((l = p.StandardOutput.ReadLine()) != null)
						{
							last = l;
							if (l.StartsWith("FAILED")) fail = l.Substring(6).Trim();
							if (l.StartsWith("NOTE ")) note = l.Substring(5).Trim();
							if (l.StartsWith("GONE ")) { gone.Clear(); foreach (string s0 in l.Substring(5).Split('|')) if (s0.Trim() != "") gone.Add(s0.Trim()); }
							if (l.StartsWith("BACK ")) { string[] w = l.Split(' '); int a0, b0; if (w.Length > 2 && int.TryParse(w[1], out a0) && int.TryParse(w[2], out b0)) { back[0] = a0; back[1] = b0; } }
							if (l.StartsWith("NOW ")) { string[] w = l.Split(new char[] { ' ' }, 4); if (w.Length > 3) { told = true; string[] tale = global::DsPack.Tale.Of("Converting: " + w[3]); string line = tale[0] + "  (step " + w[1] + " of " + w[2] + ")"; Dispatcher.BeginInvoke((Action)delegate { if ((DateTime.UtcNow - shownAt[0]).TotalSeconds < 3) return; shownAt[0] = DateTime.UtcNow; patchFile.Text = line; news.Text = tale[1]; runPart = line; runText = tale[1]; }); } }
							if (l.StartsWith("P "))
							{
								string[] q = l.Split(new char[] { ' ' }, 3); double v;
								if (q.Length > 2 && double.TryParse(q[1], System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out v))
								{ double fr = Math.Max(0, Math.Min(1, v)); string what = told && fr < 0.97 ? "" : q[2]; Dispatcher.BeginInvoke((Action)delegate { patchFill.Width = fr * patchTrack.ActualWidth; patchPct.Text = ((int)(fr * 100)) + "%"; share[0] = fr; if (what != "") patchFile.Text = runPart = global::DsPack.Tale.Of("Converting: " + (fr >= 0.97 ? "Preparing the launcher" : what))[0]; }); }
							}
						}
						p.WaitForExit(); if (p.ExitCode != 0) err = fail != "" ? fail : (last == "" ? "the converter stopped" : last);
					}
				}
				catch (Exception ex) { err = ex.Message; }
				try { if (gone.Count > 0) File.WriteAllLines(LostList, gone.ToArray()); else if (err == null && File.Exists(LostList)) File.Delete(LostList); } catch (Exception) { }
				string e0 = err, n0 = note; Dispatcher.BeginInvoke((Action)delegate
				{
					clock.Stop(); making = false; patchRate.Text = ""; if (e0 == null) { patchFill.Width = patchTrack.ActualWidth; patchPct.Text = "100%"; }
					fault = e0 ?? n0; patchHead.Text = e0 != null ? "STOPPED" : n0 != "" ? "NOT COMPLETE" : "DONE"; patchFile.Text = e0 ?? (n0 != "" ? n0 : "All game files are made.");
					news.Text = e0 != null ? "The game files could not be made: " + e0 : n0 != "" ? "Finished, but not complete: " + n0 + " Press REBUILD to make only the missing parts, or Report a bug." : repair ? (back[0] == 0 ? "Nothing was missing, all game files are there. " : back[0] == 1 ? "1 missing file was made again. " : back[0] + " missing files were made again. ") + Hint() : "All game files are made. " + Hint(); LoadNotes(); RevertPatch(e0 != null || n0 != "" ? 6000 : 2600); if (gone.Count > 0 && !goOn) Missing(gameF, gone, repair);
				});
			});
		}

		void Features()
		{
			if (wished != null && !wished.Gone) { Go(0); wished.Open(); return; }
			Sheet d = Page("Request a feature", cards["Request a feature"]); d.Keeps = true; wished = d; StackPanel[] c = Split(d, 0.42);
			c[0].Children.Add(Head("Planned & in progress"));
			string[] planned = { "Online / co-op play", "Controller button remapping", "Ultra-wide and resolution options", "NVIDIA ray tracing + frame generation" };
			foreach (string f in planned) c[0].Children.Add(Bullet(f));
			c[1].Children.Add(Head("Suggest a feature"));
			Border sb = new Border { CornerRadius = new CornerRadius(4), Background = Paint.VGrad(0x0E2630, 0x0A1E27), BorderBrush = Paint.Line, BorderThickness = new Thickness(1), Height = 168, Margin = new Thickness(0, 8, 0, 0) };
			TextBox tb = new TextBox { Background = Brushes.Transparent, Foreground = Paint.Text, CaretBrush = Paint.Text, BorderThickness = new Thickness(0), TextWrapping = TextWrapping.Wrap, AcceptsReturn = true, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Margin = new Thickness(12, 8, 12, 8), FontSize = 14 }; sb.Child = tb; c[1].Children.Add(sb);
			TextBlock msg = Paint.T("", 13, Paint.Teal); msg.Margin = new Thickness(2, 12, 0, 0); msg.TextWrapping = TextWrapping.Wrap;
			Hold send = new Hold("Send", 150, 42, 150, true) { Margin = new Thickness(0, 12, 0, 0), HorizontalAlignment = HorizontalAlignment.Left, Asks = false }; send.Rest("Send", false);
			string kept = IOPath.Combine(to, "requests.txt"); try { if (File.Exists(kept)) { string old = System.Text.RegularExpressions.Regex.Replace(File.ReadAllText(kept), "(?m)^\\d{4}-\\d\\d-\\d\\dT[\\d:]+  ", "").Trim(); if (old != "") { tb.Text = old; msg.Foreground = Paint.Gold; msg.Text = "These ideas were only kept on this PC until now. Press Send to send them."; } } } catch (Exception) { }
			send.Done += delegate { string txt = tb.Text.Trim(); if (txt == "") { msg.Foreground = Paint.Dim; msg.Text = "Type your idea first."; return; } Hand(d, send, msg, "wish", txt, "", false, delegate { tb.Clear(); try { if (File.Exists(kept)) { string z = IOPath.Combine(to, "requests.sent.txt"); File.AppendAllText(z, File.ReadAllText(kept)); File.Delete(kept); } } catch (Exception) { } }); };
			c[1].Children.Add(send); c[1].Children.Add(msg); d.Open();
		}

		static string[] Saves(string dir) { try { return Directory.Exists(dir) ? Directory.GetFiles(dir, "ds_progress*.json") : new string[0]; } catch (Exception) { return new string[0]; } }
		static string Pack(string sf, string bdir, string what)
		{
			Directory.CreateDirectory(bdir); string zip = IOPath.Combine(bdir, what + "-" + DateTime.Now.ToString("yyyyMMdd-HHmmss") + ".zip"), part = zip + ".part"; if (File.Exists(part)) File.Delete(part);
			using (ZipArchive z = ZipFile.Open(part, ZipArchiveMode.Create)) foreach (string f in Saves(sf)) { ZipArchiveEntry e = z.CreateEntry(IOPath.GetFileName(f)); e.LastWriteTime = File.GetLastWriteTime(f); using (Stream o = e.Open()) using (FileStream r = new FileStream(f, FileMode.Open, FileAccess.Read, FileShare.ReadWrite)) r.CopyTo(o); }
			if (File.Exists(zip)) File.Delete(zip); File.Move(part, zip); return zip;
		}
		string Tale(string sf)
		{
			string f = IOPath.Combine(sf, "ds_progress.json"); if (!File.Exists(f)) return ""; string t = "Last saved: " + File.GetLastWriteTime(f).ToString("f");
			try { Dictionary<string, object> d = (Dictionary<string, object>)new JavaScriptSerializer { MaxJsonLength = 64 << 20 }.DeserializeObject(File.ReadAllText(f)); object n, m; string a = d.TryGetValue("name", out n) && n != null ? n.ToString() : "", b = d.TryGetValue("map", out m) && m != null ? m.ToString() : ""; if (a != "" || b != "") t = a + (a != "" && b != "" ? "  \u00b7  " : "") + b + "\n" + t; } catch (Exception) { } return t;
		}
		void Backup()
		{
			string sf = IOPath.Combine(to, "NexusUE", "Saved"), bdir = IOPath.Combine(to, "Backups");
			Sheet d = Page("Back up saves", cards["Back up saves"]); StackPanel[] c = Split(d, 0.42); TextBlock tale = Wrap("", 13.5, Paint.Text);
			c[0].Children.Add(Head("Your saves")); c[0].Children.Add(Gap(tale, 6)); TextBlock path = Paint.T(sf, 12, Paint.Dim); path.TextWrapping = TextWrapping.Wrap; c[0].Children.Add(Gap(path, 6));
			TextBlock msg = Paint.T("", 13, Paint.Teal); StackPanel listp = new StackPanel(); string none = "No save found yet. Play the game first.";
			Action refresh = null; refresh = delegate { string t = Tale(sf); tale.Text = t == "" ? none : t; tale.Foreground = t == "" ? Paint.Dim : Paint.Text; listp.Children.Clear(); try { if (Directory.Exists(bdir)) { string[] files = Directory.GetFiles(bdir, "*.zip"); Array.Sort(files, (x, y) => File.GetLastWriteTime(y).CompareTo(File.GetLastWriteTime(x))); foreach (string z in files) listp.Children.Add(BackupRow(z, sf, bdir, msg, refresh)); } } catch (Exception) { } if (listp.Children.Count == 0) listp.Children.Add(Paint.T("No backups yet.", 13, Paint.Dim)); };
			Hold back = new Hold("Back up now", 190, 44, 190, true) { Margin = new Thickness(0, 16, 0, 0), HorizontalAlignment = HorizontalAlignment.Left, Asks = false }; back.Rest("Back up now", false);
			back.Done += delegate { try { if (Saves(sf).Length == 0) { msg.Foreground = Paint.Dim; msg.Text = none; return; } Pack(sf, bdir, "save"); refresh(); msg.Foreground = Paint.Good; msg.Text = "Backed up."; } catch (Exception ex) { msg.Foreground = Paint.Bad; msg.Text = ex.Message; } };
			c[0].Children.Add(back);
			Plate openf = Plate.Of("Open backups folder", 180); openf.Margin = new Thickness(0, 12, 0, 0); openf.Click += delegate { try { Directory.CreateDirectory(bdir); Process.Start("explorer.exe", "\"" + bdir + "\""); } catch (Exception) { } }; openf.HorizontalAlignment = HorizontalAlignment.Left; c[0].Children.Add(openf); c[0].Children.Add(Gap(msg, 10));
			msg.TextWrapping = TextWrapping.Wrap; c[1].Children.Add(Head("Backups")); c[1].Children.Add(Gap(listp, 10)); refresh(); d.Open();
		}
		FrameworkElement BackupRow(string zip, string sf, string bdir, TextBlock msg, Action refresh)
		{
			Border row = new Border { CornerRadius = new CornerRadius(3), Background = Paint.VGrad(0x12242E, 0x0D1A23), BorderBrush = Paint.Line, BorderThickness = new Thickness(1), Margin = new Thickness(0, 0, 0, 8), Padding = new Thickness(12, 8, 8, 8) };
			Grid gr = new Grid(); gr.ColumnDefinitions.Add(new ColumnDefinition()); gr.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
			StackPanel info = new StackPanel { VerticalAlignment = VerticalAlignment.Center }; info.Children.Add(Paint.T(IOPath.GetFileNameWithoutExtension(zip), 14, Paint.Text)); try { info.Children.Add(Paint.T(new FileInfo(zip).LastWriteTime.ToString("f"), 11.5, Paint.Dim)); } catch (Exception) { } gr.Children.Add(info);
			StackPanel btns = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Center }; Grid.SetColumn(btns, 1);
			Plate rest = Plate.Of("Restore", 96); bool sure = false; rest.Click += delegate
			{
				if (Playing()) { msg.Foreground = Paint.Gold; msg.Text = "Close the game first, then restore."; return; } if (!sure) { sure = true; ((TextBlock)rest.Face.Child).Text = "Sure?"; msg.Foreground = Paint.Gold; msg.Text = "This replaces your current save. A copy of it is kept. Press again to go on."; return; }
				try
				{
					string now = ""; List<string> names = new List<string>(); using (ZipArchive z = ZipFile.OpenRead(zip)) foreach (ZipArchiveEntry a in z.Entries) if (System.Text.RegularExpressions.Regex.IsMatch(a.FullName, "^ds_progress[A-Za-z0-9_]*\\.json$")) names.Add(a.FullName); if (!names.Contains("ds_progress.json")) throw new Exception("There is no save in this backup.");
					if (Saves(sf).Length > 0) now = Pack(sf, bdir, "before-restore"); Directory.CreateDirectory(sf); using (ZipArchive z = ZipFile.OpenRead(zip)) foreach (string n in names) { string part = IOPath.Combine(sf, n + ".part"); z.GetEntry(n).ExtractToFile(part, true); string t = IOPath.Combine(sf, n); if (File.Exists(t)) File.Delete(t); File.Move(part, t); }
					refresh(); who(); msg.Foreground = Paint.Good; msg.Text = "Restored." + (now == "" ? "" : " Your save from before is in the list too.");
				}
				catch (Exception ex) { msg.Foreground = Paint.Bad; msg.Text = ex.Message; }
			};
			Plate del = Plate.Of("Delete", 84); del.Margin = new Thickness(8, 0, 0, 0); bool gone = false; del.Click += delegate { if (!gone) { gone = true; ((TextBlock)del.Face.Child).Text = "Sure?"; return; } try { File.Delete(zip); } catch (Exception) { } refresh(); };
			btns.Children.Add(rest); btns.Children.Add(del); gr.Children.Add(btns); row.Child = gr; return row;
		}

		static int Start(Dictionary<string, object> c) { int s = 0; try { foreach (object v in ((Dictionary<string, object>)c["stats"]).Values) s += Convert.ToInt32(v); } catch (Exception) { } return Math.Max(1, s - 80); }
		FrameworkElement ClassesPage()
		{
			object[] cl = List("classes"); if (cl == null) return NeedInstall();
			Grid g = new Grid(); g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(320) }); g.ColumnDefinitions.Add(new ColumnDefinition());
			WrapPanel grid = new WrapPanel { Margin = new Thickness(18, 20, 10, 18) }; ScrollViewer gsv = new ScrollViewer { Content = grid, VerticalScrollBarVisibility = ScrollBarVisibility.Auto }; g.Children.Add(gsv);
			Border detail = Card(); detail.Margin = new Thickness(8, 18, 18, 18); Grid.SetColumn(detail, 1); g.Children.Add(detail); StackPanel d = new StackPanel(); detail.Child = new ScrollViewer { Content = d, VerticalScrollBarVisibility = ScrollBarVisibility.Auto };
			List<Plate> tiles = new List<Plate>();
			Action<Dictionary<string, object>> show = c =>
			{
				d.Children.Clear();
				Grid chead = new Grid(); chead.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); chead.ColumnDefinitions.Add(new ColumnDefinition());
				FrameworkElement cbig = BigImage(Str(c, "icon"), 190); if (cbig != null) { Grid.SetColumn(cbig, 0); chead.Children.Add(cbig); }
				StackPanel chs = new StackPanel { VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(cbig != null ? 22 : 0, 0, 0, 0) }; Grid.SetColumn(chs, 1); TextBlock cn = Paint.T(Str(c, "name"), 32, Paint.Gold, true); cn.FontFamily = Serif; chs.Children.Add(cn); chs.Children.Add(Gap(Paint.T("Starting Soul Level " + Start(c), 13.5, Paint.Teal, true), 4)); chead.Children.Add(chs); d.Children.Add(chead);
				Dictionary<string, object> cc = c;
				d.Children.Add(Gap(Tabs(new[] { "Overview", "Attributes" }, delegate (int tabn)
				{
					StackPanel sp = new StackPanel();
					if (tabn == 0)
					{
						sp.Children.Add(Head("Armour & equipment")); object[] gear = cc.ContainsKey("gear") ? (object[])cc["gear"] : null;
						if (gear != null) foreach (object go in gear) { object[] pr = (object[])go; sp.Children.Add(KV(pr[0].ToString(), pr[1].ToString())); }
						else sp.Children.Add(Gap(Paint.T("No starting equipment listed.", 13.5, Paint.Dim), 6));
					}
					else
					{
						sp.Children.Add(Head("Attributes")); Dictionary<string, object> st = cc.ContainsKey("stats") ? (Dictionary<string, object>)cc["stats"] : null; object[] order = List("stat_order");
						if (st != null && order != null) foreach (object o in order) { string key = o.ToString(); sp.Children.Add(StatRow(key, Convert.ToInt32(st[key]))); }
					}
					return sp;
				}), 22));
			};
			bool first = true; foreach (object o in cl) { Dictionary<string, object> c = (Dictionary<string, object>)o; Plate p = Tile(Str(c, "name"), Str(c, "name"), true, Str(c, "icon")); p.Click += delegate { show(c); PickTile(tiles, p); }; grid.Children.Add(p); tiles.Add(p); if (first) { first = false; show(c); PickTile(tiles, p); firstOf[1] = p; } }
			return g;
		}

		FrameworkElement ItemsPage()
		{
			object[] it = List("items"); if (it == null) return NeedInstall();
			List<Dictionary<string, object>> all = it.Select(o => (Dictionary<string, object>)o).ToList();
			Grid g = new Grid(); g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto }); g.RowDefinitions.Add(new RowDefinition());
			StackPanel topb = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(18, 16, 18, 10) }; g.Children.Add(topb);
			Border sb = new Border { CornerRadius = new CornerRadius(4), Background = Paint.VGrad(0x0E2630, 0x0A1E27), BorderBrush = Paint.Line, BorderThickness = new Thickness(1), Width = 300, Height = 36, Effect = Paint.Shadow(8, 2, 0.4) }; TextBox search = new TextBox { Background = Brushes.Transparent, Foreground = Paint.Text, CaretBrush = Paint.Text, BorderThickness = new Thickness(0), VerticalContentAlignment = VerticalAlignment.Center, Margin = new Thickness(12, 0, 10, 0), FontSize = 14 }; sb.Child = search; topb.Children.Add(sb); firstOf[2] = search;

			string[] gnames = { "All types", "Daggers", "Straight Swords", "Greatswords", "Curved Swords", "Axes", "Hammers", "Spears", "Bows & Crossbows", "Catalysts & Talismans", "Shields", "Helms", "Chest", "Gauntlets", "Leggings", "Rings", "Magic (Soul Arts)", "Miracles", "Items" };
			string[][] gkinds = { null, new[] { "Dagger" }, new[] { "Straight Sword" }, new[] { "Greatsword" }, new[] { "Curved Sword" }, new[] { "Axe" }, new[] { "Hammer" }, new[] { "Spear" }, new[] { "Bow", "Crossbow", "Weapon" }, new[] { "Catalyst", "Talisman" }, new[] { "Shield" }, new[] { "Helm" }, new[] { "Chest" }, new[] { "Gauntlets" }, new[] { "Leggings" }, new[] { "Ring" }, new[] { "Magic" }, new[] { "Miracle" }, new[] { "Item" } };
			int[] pick = { 0 };

			Grid body = new Grid { Margin = new Thickness(18, 2, 18, 18) }; Grid.SetRow(body, 1); g.Children.Add(body); body.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(360) }); body.ColumnDefinitions.Add(new ColumnDefinition());
			WrapPanel grid = new WrapPanel(); body.Children.Add(new ScrollViewer { Content = grid, VerticalScrollBarVisibility = ScrollBarVisibility.Auto });
			Border detail = Card(); detail.Margin = new Thickness(12, 0, 0, 0); Grid.SetColumn(detail, 1); body.Children.Add(detail); StackPanel d = new StackPanel(); detail.Child = new ScrollViewer { Content = d, VerticalScrollBarVisibility = ScrollBarVisibility.Auto };
			List<Plate> tiles = new List<Plate>();
			Action<Dictionary<string, object>> show = m =>
			{
				d.Children.Clear();
				Grid head = new Grid(); head.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); head.ColumnDefinitions.Add(new ColumnDefinition());
				FrameworkElement big = BigImage(Str(m, "icon"), 210); if (big != null) { Grid.SetColumn(big, 0); head.Children.Add(big); }
				StackPanel hs = new StackPanel { VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(big != null ? 22 : 0, 0, 0, 0) }; Grid.SetColumn(hs, 1); TextBlock mn = Paint.T(Str(m, "name"), 29, Paint.Gold, true); mn.FontFamily = Serif; mn.TextWrapping = TextWrapping.Wrap; hs.Children.Add(mn); hs.Children.Add(Gap(Paint.T(Str(m, "kind"), 13.5, Paint.Teal, true), 4)); head.Children.Add(hs); d.Children.Add(head);
				Dictionary<string, object> mm2 = m;
				d.Children.Add(Gap(Tabs(new[] { "Lore", "Stats" }, delegate (int tabn)
				{
					StackPanel sp = new StackPanel();
					if (tabn == 0)
					{
						string desc = Str(mm2, "desc");
						if (desc != "") { TextBlock dt = Paint.T(desc, 14, Paint.Text); dt.TextWrapping = TextWrapping.Wrap; dt.LineHeight = 21; sp.Children.Add(dt); }
						else sp.Children.Add(Paint.T("No description.", 13.5, Paint.Dim));
					}
					else
					{
						string[] stn = { "wt", "phys", "mag", "fire", "slash", "blow", "thrust", "poison", "bleed", "guard", "dur", "poise", "slots" }; string[] lab = { "Weight", "Physical", "Magic", "Fire", "Slash", "Blunt", "Thrust", "Poison res.", "Bleed res.", "Guard", "Durability", "Poise", "Slots" }; bool any = false;
						for (int i = 0; i < stn.Length; ++i) if (mm2.ContainsKey(stn[i]) && mm2[stn[i]] != null) { if (!any) { sp.Children.Add(Head("Stats")); any = true; } sp.Children.Add(KV(lab[i], mm2[stn[i]].ToString())); }
						bool reqs = false;
						if (mm2.ContainsKey("need") && mm2["need"] != null) { Dictionary<string, object> nd = mm2["need"] as Dictionary<string, object>; if (nd != null) { List<string> ps = new List<string>(); foreach (KeyValuePair<string, object> kv in nd) { try { if (kv.Value != null && Convert.ToInt32(kv.Value) > 0) ps.Add(kv.Key + " " + kv.Value); } catch (Exception) { } } if (ps.Count > 0) { sp.Children.Add(Gap(Head("Requirements"), any ? 22 : 0)); sp.Children.Add(KV("Needs", string.Join("   /   ", ps.ToArray()))); reqs = true; } } }
						if (!any && !reqs) sp.Children.Add(Paint.T("No combat stats.", 13.5, Paint.Dim));
					}
					return sp;
				}), 20));
			};
			Func<string, bool> fits = k => { string[] set = gkinds[pick[0]]; if (set == null) return true; for (int i = 0; i < set.Length; ++i) if (set[i] == k) return true; return false; };
			Action refill = delegate
			{
				grid.Children.Clear(); tiles.Clear(); string q = search.Text.Trim().ToLowerInvariant(); bool first = true;
				foreach (Dictionary<string, object> m in all) { if (!fits(Str(m, "kind"))) continue; if (q != "" && !Str(m, "name").ToLowerInvariant().Contains(q)) continue; Dictionary<string, object> mm = m; Plate p = Tile(Str(m, "name"), Str(m, "name") + "  \u2014  " + Str(m, "kind"), false, Str(m, "icon")); p.Click += delegate { show(mm); PickTile(tiles, p); }; grid.Children.Add(p); tiles.Add(p); if (first) { first = false; show(mm); PickTile(tiles, p); } }
				if (first) { d.Children.Clear(); d.Children.Add(Paint.T("Nothing matches.", 14, Paint.Dim)); }
			};
			topb.Children.Add(Dropdown(gnames, pick, delegate { refill(); }));
			search.TextChanged += delegate { refill(); }; refill(); return g;
		}

		FrameworkElement Dropdown(string[] names, int[] pick, Action changed)
		{
			Plate dd = new Plate { Height = 36, Rest = Paint.VGrad(0x163742, 0x0E2630), Over = Paint.VGrad(0x215561, 0x143540), Edge = Paint.Line, Margin = new Thickness(10, 0, 0, 0), Effect = Paint.Shadow(8, 2, 0.4) }; dd.Face.CornerRadius = new CornerRadius(4); dd.Face.Padding = new Thickness(14, 0, 10, 0);
			StackPanel row = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center }; TextBlock lbl = Paint.T(names[pick[0]], 13.5, Paint.Text); lbl.VerticalAlignment = VerticalAlignment.Center; lbl.MinWidth = 150; WpfPath chev = new WpfPath { Data = Geometry.Parse("M 0,0 L 5,5 L 10,0"), Stroke = Paint.Gold, StrokeThickness = 1.5, Margin = new Thickness(10, 2, 0, 0), VerticalAlignment = VerticalAlignment.Center }; row.Children.Add(lbl); row.Children.Add(chev); dd.Face.Child = row;
			Popup pop = new Popup { PlacementTarget = dd, Placement = PlacementMode.Bottom, StaysOpen = false, AllowsTransparency = true, HorizontalOffset = 0, VerticalOffset = 4 };
			Border pb = new Border { Background = Paint.Panel, BorderBrush = Paint.Line, BorderThickness = new Thickness(1), MinWidth = 210 }; StackPanel pl = new StackPanel { Margin = new Thickness(0, 4, 0, 4) }; pb.Child = new ScrollViewer { MaxHeight = 420, Content = pl, VerticalScrollBarVisibility = ScrollBarVisibility.Auto }; pop.Child = pb;
			for (int i = 0; i < names.Length; ++i) { int n = i; Plate op = new Plate { Height = 34, Rest = Brushes.Transparent, Over = Paint.FieldUp, Edge = Brushes.Transparent }; op.Face.CornerRadius = new CornerRadius(0); op.Face.Padding = new Thickness(14, 0, 14, 0); TextBlock t = Paint.T(names[i], 13.5, Paint.Text); t.VerticalAlignment = VerticalAlignment.Center; op.Face.Child = t; op.Click += delegate { pick[0] = n; lbl.Text = names[n]; pop.IsOpen = false; changed(); }; pl.Children.Add(op); }
			dd.Click += delegate { pop.IsOpen = !pop.IsOpen; }; return dd;
		}

		Plate Tile(string label, string tip, bool big, string icon)
		{
			double n = big ? 76 : 64; Plate p = new Plate { Width = n, Height = n, Rest = Paint.VGrad(0x183B46, 0x0E2630), Over = Paint.VGrad(0x215561, 0x143540), Edge = Paint.Line, Margin = new Thickness(6), Effect = Paint.Shadow(9, 2, 0.45) };
			p.Face.CornerRadius = new CornerRadius(3); p.Face.BorderThickness = new Thickness(1); p.RenderTransformOrigin = new Point(0.5, 0.5); p.RenderTransform = new SkewTransform(-9, 0);
			Grid gg = new Grid { RenderTransformOrigin = new Point(0.5, 0.5), RenderTransform = new SkewTransform(9, 0) };
			bool pic = false;
			if (!string.IsNullOrEmpty(icon)) { try { string fp = IOPath.Combine(to, icon.Replace('/', '\\')); if (File.Exists(fp)) { BitmapImage bi = new BitmapImage(); bi.BeginInit(); bi.CacheOption = BitmapCacheOption.OnLoad; bi.UriSource = new Uri(fp); bi.EndInit(); bi.Freeze(); Image im = new Image { Source = bi, Stretch = Stretch.Uniform, Margin = new Thickness(big ? 7 : 6) }; RenderOptions.SetBitmapScalingMode(im, BitmapScalingMode.HighQuality); gg.Children.Add(im); pic = true; } } catch (Exception) { } }
			if (!pic) { TextBlock t = Paint.T(Initials(label), big ? 24 : 20, Paint.Gold, true); t.FontFamily = Serif; t.HorizontalAlignment = HorizontalAlignment.Center; t.VerticalAlignment = VerticalAlignment.Center; gg.Children.Add(t); }
			Border under = new Border { Height = 5, CornerRadius = new CornerRadius(2.5), Background = Paint.Teal, VerticalAlignment = VerticalAlignment.Bottom, HorizontalAlignment = HorizontalAlignment.Stretch, Margin = new Thickness(7, 0, 7, -4), Visibility = Visibility.Collapsed, Effect = Paint.Shadow(12, 0, 0.95, 0x1FB6C8) }; gg.Children.Add(under); p.Tag = under;
			p.Face.Child = gg; p.ToolTip = tip; return p;
		}
		FrameworkElement BigImage(string icon, double size)
		{
			if (string.IsNullOrEmpty(icon)) return null; string fp = IOPath.Combine(to, icon.Replace('/', '\\')); if (!File.Exists(fp)) return null;
			try
			{
				BitmapImage bi = new BitmapImage(); bi.BeginInit(); bi.CacheOption = BitmapCacheOption.OnLoad; bi.UriSource = new Uri(fp); bi.EndInit(); bi.Freeze();
				Border box = new Border { Width = size, Height = size, CornerRadius = new CornerRadius(6), Background = Paint.VGrad(0x16343E, 0x0C2029), BorderBrush = Paint.Line, BorderThickness = new Thickness(1), Effect = Paint.Shadow(20, 4, 0.5), HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Top };
				Grid gg = new Grid(); RadialGradientBrush glow = new RadialGradientBrush(Color.FromArgb(55, 31, 182, 200), Color.FromArgb(0, 31, 182, 200)); glow.Freeze(); gg.Children.Add(new Ellipse { Fill = glow, Margin = new Thickness(size * 0.1) });
				Image im = new Image { Source = bi, Stretch = Stretch.Uniform, Margin = new Thickness(size * 0.12) }; RenderOptions.SetBitmapScalingMode(im, BitmapScalingMode.HighQuality); gg.Children.Add(im);
				box.Child = gg; return box;
			}
			catch (Exception) { return null; }
		}
		void PickTile(List<Plate> all, Plate on) { foreach (Plate q in all) { bool s = q == on; q.Rest = s ? Paint.VGrad(0x23606E, 0x133C47) : Paint.VGrad(0x183B46, 0x0E2630); q.Over = s ? Paint.VGrad(0x2A6E7D, 0x184451) : Paint.VGrad(0x215561, 0x143540); q.Edge = s ? Paint.TealUp : Paint.Line; q.Face.BorderThickness = new Thickness(s ? 2.5 : 1); q.Effect = s ? Paint.Shadow(24, 6, 1.0, 0x1FB6C8) : Paint.Shadow(9, 2, 0.45); Border u = q.Tag as Border; if (u != null) u.Visibility = s ? Visibility.Visible : Visibility.Collapsed; q.Dress(); } }
		static string Initials(string s) { s = (s ?? "").Trim(); if (s == "") return "?"; string[] w = s.Split(' '); if (w.Length >= 2 && w[0].Length > 0 && w[1].Length > 0) return ("" + w[0][0] + w[1][0]).ToUpperInvariant(); return (s.Length >= 2 ? s.Substring(0, 2) : s).ToUpperInvariant(); }
		Border Card() { return new Border { CornerRadius = new CornerRadius(4), Background = Paint.A(0.5, 0x0B1A24), Effect = Paint.Shadow(22, 5, 0.5), BorderBrush = Paint.A(0.55, 0x1F4A54), BorderThickness = new Thickness(1), Padding = new Thickness(20, 16, 14, 16) }; }
		static TextBlock Head(string s) { TextBlock t = Paint.T(s, 14.5, Paint.Gold, true); t.FontFamily = Serif; return t; }

		FrameworkElement Tabs(string[] names, Func<int, FrameworkElement> build)
		{
			Grid g = new Grid(); g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto }); g.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto });
			StackPanel strip = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 0, 0, 16) }; g.Children.Add(strip);
			Border hostb = new Border(); Grid.SetRow(hostb, 1); g.Children.Add(hostb);
			List<Plate> tp = new List<Plate>();
			Action<int> pick = null;
			pick = delegate (int n)
			{
				for (int i = 0; i < tp.Count; ++i) { bool s = i == n; StackPanel col = (StackPanel)tp[i].Face.Child; ((TextBlock)col.Children[0]).Foreground = s ? Paint.Text : Paint.Dim; ((Border)col.Children[1]).Visibility = s ? Visibility.Visible : Visibility.Collapsed; }
				hostb.Child = build(n);
			};
			for (int i = 0; i < names.Length; ++i)
			{
				int n = i; Plate p = new Plate { Height = 40, Rest = Brushes.Transparent, Over = Paint.A(0.05, 0xFFFFFF), Edge = Brushes.Transparent, Margin = new Thickness(0, 0, 10, 0) }; p.Face.CornerRadius = new CornerRadius(0); p.Face.Padding = new Thickness(6, 0, 6, 0);
				StackPanel col = new StackPanel { VerticalAlignment = VerticalAlignment.Bottom };
				TextBlock tt = Paint.T(names[i], 15, Paint.Dim, true); tt.FontFamily = Serif; tt.FontWeight = FontWeights.Bold; tt.HorizontalAlignment = HorizontalAlignment.Center; col.Children.Add(tt);
				Border u = new Border { Height = 3, CornerRadius = new CornerRadius(1.5), Background = Paint.Teal, Margin = new Thickness(0, 6, 0, 0), Visibility = Visibility.Collapsed, Effect = Paint.Shadow(10, 0, 0.9, 0x1FB6C8) }; col.Children.Add(u);
				p.Face.Child = col; p.Click += delegate { pick(n); }; strip.Children.Add(p); tp.Add(p);
			}
			pick(0); return g;
		}
		static T Gap<T>(T e, double top) where T : FrameworkElement { e.Margin = new Thickness(0, top, 0, 0); return e; }
		FrameworkElement NeedInstall() { Grid g = new Grid(); g.Children.Add(Paint.T("Install the game first to browse this.", 15, Paint.Dim)); ((TextBlock)g.Children[0]).HorizontalAlignment = HorizontalAlignment.Center; ((TextBlock)g.Children[0]).VerticalAlignment = VerticalAlignment.Center; return g; }
		FrameworkElement StatRow(string name, int v) { Grid g = new Grid { Height = 30 }; g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(120) }); g.ColumnDefinitions.Add(new ColumnDefinition()); g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(34) }); TextBlock nm = Paint.T(name, 13.5, Paint.Dim); nm.VerticalAlignment = VerticalAlignment.Center; g.Children.Add(nm); Border track = new Border { Height = 8, CornerRadius = new CornerRadius(2), Background = Paint.Field, VerticalAlignment = VerticalAlignment.Center }; Grid.SetColumn(track, 1); g.Children.Add(track); Border fill = new Border { Height = 8, Width = Math.Max(4, v / 40.0 * 240), CornerRadius = new CornerRadius(2), Background = Paint.Teal, HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Center }; Grid.SetColumn(fill, 1); g.Children.Add(fill); TextBlock val = Paint.T(v.ToString(), 13.5, Paint.Text, true); val.HorizontalAlignment = HorizontalAlignment.Right; val.VerticalAlignment = VerticalAlignment.Center; Grid.SetColumn(val, 2); g.Children.Add(val); return g; }
		FrameworkElement KV(string k, string v) { Grid g = new Grid { Height = 26 }; g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(140) }); g.ColumnDefinitions.Add(new ColumnDefinition()); TextBlock a = Paint.T(k, 13.5, Paint.Dim); a.VerticalAlignment = VerticalAlignment.Center; g.Children.Add(a); TextBlock b = Paint.T(v, 13.5, Paint.Text); b.VerticalAlignment = VerticalAlignment.Center; b.TextWrapping = TextWrapping.Wrap; Grid.SetColumn(b, 1); g.Children.Add(b); return g; }

		void Comp() { try { string p = IOPath.Combine(to, "compendium.json"); if (File.Exists(p)) comp = (Dictionary<string, object>)new JavaScriptSerializer { MaxJsonLength = 64 << 20 }.DeserializeObject(File.ReadAllText(p)); } catch (Exception) { comp = null; } }
		object[] List(string key) { try { return comp != null && comp.ContainsKey(key) ? (object[])comp[key] : null; } catch (Exception) { return null; } }
		static string Str(Dictionary<string, object> d, string k) { return d != null && d.ContainsKey(k) && d[k] != null ? d[k].ToString() : ""; }
		static int Num(Dictionary<string, object> d, string k) { try { return d.ContainsKey(k) ? Convert.ToInt32(d[k]) : 0; } catch (Exception) { return 0; } }

		void Open(string url) { try { Process.Start(new ProcessStartInfo(url) { UseShellExecute = true }); } catch (Exception) { } }

		bool Unmade()
		{
#if CLEAN
			return Work.Unmade(to) || Work.Voices(to) != "";
#else
			return false;
#endif
		}
		string Waiting() { try { string f = IOPath.Combine(to, "Launcher.update"); return File.Exists(f) ? Sha(f) : ""; } catch (Exception) { return ""; } }

		bool Behind() { string w = Waiting(); return w != "" && mine != "" && w != mine && w != skip; }
		bool OnlyVoices() {
#if CLEAN
			return !Work.Unmade(to) && Work.Voices(to) != "";
#else
			return false;
#endif
		}
		string Spoken() {
#if CLEAN
			return Work.Voices(to);
#else
			return "";
#endif
		}
		string Hint() { return away ? "The game is running." : OnlyVoices() ? "Press MAKE VOICES: the " + Spoken() + " voices are made out of your own game files. This takes about a minute." : Unmade() ? (Work.Small(to) ? "Press REBUILD: a few new things are added to your game files. This takes a few minutes." : "Press REBUILD: your game files are made once more on this computer, about an hour, depending on the processor and the drive.") : Behind() ? "Press RESTART to finish the update." : "Ready to play."; }
		void Next() { if (play != null) play.Rest(away ? "PLAYING" : OnlyVoices() ? "MAKE VOICES" : Unmade() ? "REBUILD" : Behind() ? "RESTART" : "PLAY", false); }
		void Play()
		{
			if (patching) return;
			if (away && Playing()) { Run(); return; }
			if (Unmade()) { Reinstall(); return; }
			if (Behind()) { try { ProcessStartInfo s = new ProcessStartInfo(IOPath.Combine(to, "Launcher.exe")) { WorkingDirectory = to, UseShellExecute = false }; s.EnvironmentVariables["RDSE_RESTARTED"] = "1"; Swap(to); Process.Start(s); Close(); } catch (Exception e) { skip = Waiting(); Next(); news.Text = "Please close the launcher and open it again (" + e.Message + ")."; } return; }
			Run();
		}
		bool away; DispatcherTimer watch; Action here;
		void Run()
		{
			try { Process.Start(new ProcessStartInfo(IOPath.Combine(to, Work.Name + ".exe")) { WorkingDirectory = to, UseShellExecute = true }); } catch (Exception e) { news.Text = "The game could not be started: " + e.Message; return; }
			away = true; Next(); news.Text = Hint(); perch.Quiet("Demons Souls is running"); GC.Collect(); int beats = 0; bool seen = false;
			if (watch != null) watch.Stop(); watch = new DispatcherTimer { Interval = TimeSpan.FromSeconds(3) };
			watch.Tick += delegate { ++beats; if (Playing()) { seen = true; return; } if (!seen && beats < 10) return; watch.Stop(); Home(); }; watch.Start();
		}
		void Home()
		{
			away = false; if (perch.In) perch.Raise(); Next(); news.Text = Hint(); if (who != null) who(); if (here != null) here(); After();
		}
		string SettingsFile { get { return IOPath.Combine(to, "NexusUE", "Saved", "Config", "Windows", "GameUserSettings.ini"); } }
		string ResetSettings()
		{
			try { string f = SettingsFile, old = f + ".before"; if (File.Exists(f)) { if (File.Exists(old)) File.Delete(old); File.Move(f, old); } return ""; } catch (Exception e) { return e.Message; }
		}
		void Again(string why)
		{
			try { ProcessStartInfo s = new ProcessStartInfo(IOPath.Combine(to, "Launcher.exe")) { WorkingDirectory = to, UseShellExecute = false }; s.EnvironmentVariables["RDSE_NOTE"] = why; Swap(to); Process.Start(s); Close(); }
			catch (Exception e) { news.Text = "The settings are back to normal. Please close the launcher and open it again (" + e.Message + ")."; }
		}
		void LoadNotes()
		{
			string txt = ""; try { string p = IOPath.Combine(to, "patchnotes.txt"); if (File.Exists(p)) txt = File.ReadAllText(p).Trim(); } catch (Exception) { } if (txt == "") txt = "Beta build. Thanks for testing."; home.Body.Children.Clear();
			int heads = 0;
			foreach (string q in txt.Replace("\r", "").Split('\n'))
			{
				string line = q.Trim(); if (System.Text.RegularExpressions.Regex.IsMatch(line, "^V\\d[\\d.]*$") && ++heads > 1) break;
				if (line == "") { home.Body.Children.Add(new Border { Height = 9 }); continue; }
				if (System.Text.RegularExpressions.Regex.IsMatch(line, "^V\\d[\\d.]*$")) { TextBlock h = Paint.T(line, 16, Paint.Gold, true); h.FontFamily = Serif; h.Margin = new Thickness(0, home.Body.Children.Count > 0 ? 8 : 0, 0, 0); home.Body.Children.Add(h); continue; }
				if (line.Length > 3 && !line.StartsWith("- ") && line == line.ToUpperInvariant() && char.IsLetter(line[0])) { TextBlock h = Paint.T(line, 13, Paint.Teal, true); h.Margin = new Thickness(0, 6, 0, 2); home.Body.Children.Add(h); continue; }
				home.Body.Children.Add(line.StartsWith("- ") ? Bullet(line.Substring(2)) : Wrap(line, 14, Paint.Text));
			}
		}

		static string Sha(string path) { using (FileStream f = File.OpenRead(path)) using (System.Security.Cryptography.SHA256 sha = System.Security.Cryptography.SHA256.Create()) { byte[] h = sha.ComputeHash(f); StringBuilder sb = new StringBuilder(h.Length * 2); foreach (byte x in h) sb.Append(x.ToString("x2")); return sb.ToString(); } }

		void Auth(WebClient c) { if (acct != null && !string.IsNullOrEmpty(acct.Token)) c.Headers.Add("Authorization", "Bearer " + acct.Token); }
		static bool Is401(Exception ex) { WebException we = ex as WebException; HttpWebResponse r = we != null ? we.Response as HttpWebResponse : null; return r != null && (r.StatusCode == HttpStatusCode.Unauthorized || r.StatusCode == HttpStatusCode.Forbidden); }
		void Got(Dictionary<string, object> o) { string t = AuthClient.Get(o, "token"), i = AuthClient.Get(o, "id"), n = AuthClient.Get(o, "name"); if (t != "") acct.Token = t; if (i != "") acct.Id = i; if (n != "") acct.Name = n; acct.Save(to); who(); social.Nudge(); }
		void SignIn(Action done) { SignIn(done, false); }
		void SignIn(Action done, bool safer)
		{
			if (perch.In) perch.Raise(); Sheet was = drawer.Cur, d = Page(safer ? "Make your account safe" : "Sign in", me); if (was != null && was.Keeps && !was.Gone) d.Back = was;
			Gate g = new Gate(d.Body, safer ? acct.Token : "", safer ? acct.Name : "") { Got = Got, End = delegate { d.Close(); if (done != null) done(); } }; if (safer) g.Secure(); else g.In(); d.Open();
		}
		void Lower() { if (!patching) { WindowState = WindowState.Minimized; return; } perch.Lower(); perch.Give(runTitle, runShare, runPart, runText, runUnder); }
		void Run_(string title, double share, string part, string text, string under) { runTitle = title; runShare = share; runPart = part; runText = text; runUnder = under; perch.Give(title, share, part, text, under); if (TaskbarItemInfo != null) TaskbarItemInfo.ProgressValue = share; }
		void Panel(string head, string file)
		{
			patching = true; Calm.Begin(); TaskbarItemInfo = new System.Windows.Shell.TaskbarItemInfo { ProgressState = System.Windows.Shell.TaskbarItemProgressState.Normal }; Run_(head == "PATCHING" ? "Updating the game" : "Making your game files", 0, file, "", "");
			patchHead.Text = head; patchRate.Text = ""; patchPct.Text = ""; patchFile.Text = file; patchFill.Width = 0; patchPanel.Visibility = Visibility.Visible; patchPanel.Opacity = 0; patchGrow.ScaleX = 0.0001; playBtns.Opacity = 1;
			double[] t = { 0 }; Action<double>[] anim = new Action<double>[1];
			anim[0] = delegate (double dt) { Clock.Wake(0.25); t[0] += dt; double k = Math.Min(1, t[0] / 0.32); double e = 1 - (1 - k) * (1 - k); patchGrow.ScaleX = 0.0001 + e * 0.9999; patchPanel.Opacity = e; playBtns.Opacity = 1 - e; if (k >= 1) { playBtns.Visibility = Visibility.Collapsed; Clock.Beat -= anim[0]; } };
			Clock.Beat += anim[0]; Clock.Wake();
		}
		bool Playing()
		{
			string home = IOPath.GetFullPath(to).TrimEnd('\\') + "\\"; foreach (string n in new[] { Work.Name, "NexusUE-Win64-Shipping", "NexusUE" }) foreach (Process p in Process.GetProcessesByName(n)) { try { if (!p.HasExited && p.MainModule.FileName.StartsWith(home, StringComparison.OrdinalIgnoreCase)) return true; } catch (Exception) { } } return false;
		}
		void StartUpdate()
		{
			if (patching) return;
			if (Playing()) { news.Text = "The game is still running. Close it first, then press Update."; return; }
			if (acct == null || string.IsNullOrEmpty(acct.Token)) { SignIn(delegate { StartUpdate(); }); return; }
			Panel("PATCHING", "Checking for updates \u2026");
			string baseUrl = DsHome.Net("update.txt");
			if (string.IsNullOrEmpty(baseUrl)) { PatchFail("No update server is set yet."); return; }
			if (!baseUrl.EndsWith("/")) baseUrl += "/"; string bu = baseUrl;
			ThreadPool.QueueUserWorkItem(delegate { RunPatch(bu); });
		}
		void PatchFail(string msg) { PatchFail(msg, 2600); }
		void PatchFail(string msg, int ms) { patchHead.Text = "UPDATE"; patchRate.Text = ""; patchPct.Text = ""; patchFile.Text = msg; RevertPatch(ms); }
		void Refused(string msg) { news.Text = msg; PatchFail(msg, 9000); patchHead.Text = "UPDATE REFUSED"; }
		void RevertPatch(int ms)
		{
			Calm.End(); if (TaskbarItemInfo != null) TaskbarItemInfo.ProgressState = System.Windows.Shell.TaskbarItemProgressState.None; string end = patchHead.Text; Run_(end == "" ? "Launcher" : end.Substring(0, 1) + end.Substring(1).ToLowerInvariant(), patchPct.Text == "100%" ? 1 : runShare, patchFile.Text, "", "Click here to open the launcher."); perch.Pin();
			DispatcherTimer dt = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(ms) };
			dt.Tick += delegate { dt.Stop(); double[] t = { 0 }; Action<double>[] an = new Action<double>[1]; an[0] = delegate (double d) { Clock.Wake(0.25); t[0] += d; double k = Math.Min(1, t[0] / 0.28); double e = k * k; patchGrow.ScaleX = 1 - e * 0.9999; patchPanel.Opacity = 1 - e; if (playBtns.Visibility != Visibility.Visible) Next(); playBtns.Visibility = Visibility.Visible; playBtns.Opacity = e; if (k >= 1) { patchPanel.Visibility = Visibility.Collapsed; patching = false; Next(); Clock.Beat -= an[0]; } }; Clock.Beat += an[0]; Clock.Wake(); };
			dt.Start();
		}

		public static bool Swap(string root)
		{
			string neu = IOPath.Combine(root, "Launcher.update"), exe = IOPath.Combine(root, "Launcher.exe"), part = exe + ".part", old = IOPath.Combine(root, "Launcher.old");
			try
			{
				try { if (File.Exists(old)) File.Delete(old); } catch (Exception) { old = IOPath.Combine(root, "Launcher.old" + DateTime.Now.Ticks); }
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
		static DateTime asked = DateTime.MinValue;

		void Fetch(string url, string tmp, string want, Action<long> got, Action<string> say)
		{
			for (int k = 0; ; ++k)
			{
				double gap = 140 - (DateTime.UtcNow - asked).TotalMilliseconds; if (gap > 0 && gap <= 140) Thread.Sleep((int)gap); asked = DateTime.UtcNow; long had = 0;
				try
				{
					using (WebClient c = new Secure()) { c.Headers.Add("User-Agent", DsHome.Engine); Auth(c); using (Stream s = c.OpenRead(url)) using (FileStream o = File.Create(tmp)) { byte[] buf = new byte[65536]; int rd; while ((rd = s.Read(buf, 0, buf.Length)) > 0) { o.Write(buf, 0, rd); had += rd; got(rd); } } }
					if (Sha(tmp) == want) return; throw new IOException("a file did not arrive whole");
				}
				catch (Exception ex)
				{
					WebException we = ex as WebException; HttpWebResponse r = we != null ? we.Response as HttpWebResponse : null; bool full = ex is IOException && (System.Runtime.InteropServices.Marshal.GetHRForException(ex) & 0xFFFF) == 112;
					if (k >= 9 || full || Is401(ex) || r != null && r.StatusCode == HttpStatusCode.NotFound) throw;
					double q; int wait = 3 + 4 * k; if (r != null && double.TryParse(r.Headers["Retry-After"], System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out q)) wait = (int)Math.Min(330, Math.Max(wait, q + 1));
					got(-had); for (int left = wait; left > 0; --left) { say((r != null ? "The server is busy" : "The connection broke off") + ", going on by itself in " + left + " s \u2026"); Thread.Sleep(1000); }
				}
			}
		}
		Dictionary<string, object> Listed(string baseUrl)
		{
			ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12; byte[] d; try { using (WebClient c = new Secure()) { c.Headers.Add("User-Agent", DsHome.Engine); Auth(c); d = c.DownloadData(baseUrl + "manifest.signed"); } } catch (WebException e) { HttpWebResponse a = e.Response as HttpWebResponse; if (a != null && a.StatusCode == HttpStatusCode.NotFound) throw new Unsigned("This update is not signed by us. Nothing was changed."); throw; }
			byte[] b = Seal.Open(d); if (b == null) throw new Unsigned("This update is not signed by us. Nothing was changed."); Dictionary<string, object> m = (Dictionary<string, object>)new JavaScriptSerializer { MaxJsonLength = 1 << 26 }.DeserializeObject(Encoding.UTF8.GetString(b)); string v = m.ContainsKey("version") ? Convert.ToString(m["version"]) : "";
			if (Seal.Order(v, DsHome.Version(to)) < 0) throw new Unsigned("The server offers an older version (" + v + ") than yours. Nothing was changed."); return m;
		}
		void RunPatch(string baseUrl)
		{
			string err = null, newVer = ""; List<string[]> todo = new List<string[]>(); long total = 0;
			try
			{
				Dictionary<string, object> m = Listed(baseUrl);
				if (m.ContainsKey("version")) newVer = Convert.ToString(m["version"]);
				object[] fs = (object[])m["files"];
				foreach (object o in fs) { Dictionary<string, object> fe = (Dictionary<string, object>)o; string p = Convert.ToString(fe["p"]); if (!Seal.Inside(p)) throw new Unsigned("This update holds a file with a wrong place. Nothing was changed."); long n = Convert.ToInt64(fe["n"]); string h = Convert.ToString(fe["h"]).ToLowerInvariant(); string local = IOPath.Combine(to, p.Replace('/', '\\')); if (!File.Exists(local) || Sha(local) != h) { todo.Add(new string[] { p, h }); total += n; } }
			}
			catch (Unsigned ex) { err = "!" + ex.Message; }
			catch (Exception ex) { err = Is401(ex) ? "AUTH" : ex.Message; }
			if (err != null) { string e0 = err; Dispatcher.BeginInvoke((Action)delegate { if (e0 == "AUTH") { acct.Token = ""; acct.Save(to); PatchFail("Please sign in to download updates."); SignIn(delegate { StartUpdate(); }); } else if (e0.StartsWith("!")) Refused(e0.Substring(1)); else PatchFail("Could not reach the update server."); }); return; }
			if (todo.Count == 0) { string v0 = newVer; Dispatcher.BeginInvoke((Action)delegate { patchHead.Text = "UP TO DATE"; patchFill.Width = patchTrack.ActualWidth; patchPct.Text = "100%"; patchRate.Text = ""; patchFile.Text = "You already have the newest version" + (v0 == "" ? "." : " (" + v0 + ")."); RevertPatch(2200); }); return; }
			long done = 0; int i = 0; long lastB = 0; DateTime lastT = DateTime.UtcNow; int cnt = todo.Count;
			Dispatcher.BeginInvoke((Action)delegate { patchFile.Text = "Downloading " + cnt + (cnt == 1 ? " file \u2026" : " files \u2026"); });
			try
			{
				foreach (string[] it in todo)
				{
					i++; string p = it[0]; string local = IOPath.Combine(to, p.Replace('/', '\\')); string tmp = local + ".new"; Directory.CreateDirectory(IOPath.GetDirectoryName(local));
					Fetch(baseUrl + Uri.EscapeUriString(p), tmp, it[1], delegate (long rd) { done += rd; DateTime now = DateTime.UtcNow; double el = (now - lastT).TotalSeconds; if (el >= 0.25) { double rr = Math.Max(0, (done - lastB) / el); lastB = done; lastT = now; long dd = done; int ii = i; string nm = IOPath.GetFileName(p); double frac = total > 0 ? Math.Max(0, Math.Min(1, (double)dd / total)) : 0; Dispatcher.BeginInvoke((Action)delegate { patchFill.Width = frac * patchTrack.ActualWidth; patchPct.Text = ((int)(frac * 100)) + "%"; patchRate.Text = (rr / 1048576.0).ToString("0.0") + " MB/s"; patchFile.Text = nm + "  (" + ii + "/" + cnt + ")"; Run_("Updating the game", frac, "File " + ii + " of " + cnt, "The new files of this version are downloaded and put in their places.", patchRate.Text); }); } }, delegate (string t) { Dispatcher.BeginInvoke((Action)delegate { patchRate.Text = ""; patchFile.Text = t; }); });
					try { if (File.Exists(local)) File.Delete(local); } catch (Exception) { } File.Move(tmp, local);
				}
				Swap(to);
				try { File.WriteAllText(IOPath.Combine(to, "version.txt"), newVer); } catch (Exception) { }
			}
			catch (Exception ex) { err = Is401(ex) ? "AUTH" : ex.Message; }
			string fver = newVer;
			Dispatcher.BeginInvoke((Action)delegate { if (err == "AUTH") { acct.Token = ""; acct.Save(to); PatchFail("Please sign in to download updates."); SignIn(delegate { StartUpdate(); }); return; } if (err != null) { PatchFail("Update stopped: " + err); return; } patchFill.Width = patchTrack.ActualWidth; patchPct.Text = "100%"; patchRate.Text = ""; patchHead.Text = "DONE"; patchFile.Text = "Updated to " + (fver == "" ? "the newest version" : fver) + ". " + Hint(); news.Text = Hint(); LoadNotes(); RevertPatch(3400); });
		}
		void Updates(bool loud)
		{
			string baseUrl = DsHome.Net("update.txt"); if (string.IsNullOrEmpty(baseUrl)) { if (loud) news.Text = "No update server is set yet."; return; }
			if (!baseUrl.EndsWith("/")) baseUrl += "/"; string bu = baseUrl; string have = DsHome.Version(to);
			if (loud) news.Text = "Checking for updates \u2026"; ThreadPool.QueueUserWorkItem(delegate
			{
				string there = null, err = null;
				try { Dictionary<string, object> m = Listed(bu); there = m.ContainsKey("version") ? Convert.ToString(m["version"]) : ""; }
				catch (Unsigned e) { err = "!" + e.Message; }
				catch (Exception e) { err = Is401(e) ? "AUTH" : e.Message; }
				string t2 = there, e2 = err; Dispatcher.BeginInvoke((Action)delegate { if (e2 == "AUTH") { news.Text = "Sign in to download updates \u2014 press Update."; return; } if (e2 != null) { if (e2.StartsWith("!")) news.Text = e2.Substring(1); else if (loud) news.Text = "Could not reach the update server."; return; } bool avail = t2 != "" && t2 != have; news.Text = avail ? "Update available: " + t2 + " \u2014 press Update to patch." : Unmade() || Behind() ? Hint() : "You have the newest version."; if (avail && !loud && DsHome.Flag("autoupdate", false) && !patching) StartUpdate(); });
			});
		}
		static string About(string to) { string w = DsHome.Engine + "  " + DsHome.Version(to) + "\r\n"; try { Machine.Look(); w += "graphics card: " + Machine.Card + "  " + Machine.CardGb.ToString("0.0", System.Globalization.CultureInfo.InvariantCulture) + " GB\r\n"; } catch (Exception) { } return w + "Windows: " + Environment.OSVersion + "  CPUs " + Environment.ProcessorCount + "\r\n"; }
		void Hand(Sheet d, Hold send, TextBlock msg, string kind, string text, string detail, bool logs, Action sent)
		{
			if (string.IsNullOrEmpty(acct.Token)) { msg.Foreground = Paint.Gold; msg.Text = "Please sign in first, then press Send again."; SignIn(null); return; }
			string token = acct.Token, ver = DsHome.Version(to); msg.Foreground = Paint.Teal; msg.Text = "Sending \u2026"; send.IsEnabled = false;
			ThreadPool.QueueUserWorkItem(delegate
			{
				string id; int c = Reports.Send(token, kind, text, detail, ver, out id); bool whole = true;
				if (c == 200 && logs) { string zip = IOPath.Combine(IOPath.GetTempPath(), "rdse_" + Guid.NewGuid().ToString("N") + ".zip"); try { Reports.Pack(to, zip, About(to)); whole = Reports.Logs(token, id, zip) == 200; } catch (Exception) { whole = false; } try { File.Delete(zip); } catch (Exception) { } }
				Dispatcher.BeginInvoke((Action)delegate
				{
					send.IsEnabled = true; if (c == 401) { acct.Token = ""; acct.Save(to); } if (c != 200) { msg.Foreground = Paint.Bad; msg.Text = c == 401 ? "You are signed out. Sign in and press Send again." : c == 429 ? "That is enough for today. Please try again tomorrow." : c == 0 ? "The server could not be reached. Your text is still here, please try again later." : "The server did not take it (" + c + ")."; if (c == 401) SignIn(null); return; }
					msg.Foreground = Paint.Good; msg.Text = whole ? "Sent. Thank you!" : "Your text was sent, but the log files did not get through. Thank you!"; if (sent != null) sent();
				});
			});
		}
		void Report() { Report(null); }
		void Report(Fall fell)
		{
			if (fell == null && told != null && !told.Gone && toldOf == fault) { Go(0); told.Open(); return; }
			string more = fell != null ? fell.Detail : fault != "" ? "Making the game files: " + fault : "", kind = more != "" ? "error" : "issue"; Sheet d = Page(fell != null ? "The game stopped" : "Report a bug", cards["Report a bug"]); d.Keeps = true; if (fell == null) { told = d; toldOf = fault; } else d.Closed += delegate { asking = false; };
			d.Body.Children.Add(Wrap(fell != null ? "Last time the game did not close the normal way. Send a report, so that it can be repaired?" : "Tell what is wrong. The report goes straight to the developer.", 14, Paint.Text)); StackPanel lead = new StackPanel { Margin = new Thickness(0, 14, 0, 0) }; d.Body.Children.Add(lead); Grid g = new Grid(); lead.Children.Add(g); g.ColumnDefinitions.Add(new ColumnDefinition()); g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(262) }); StackPanel l = new StackPanel(), r = new StackPanel { Margin = new Thickness(26, 0, 0, 0) }; Grid.SetColumn(r, 1); g.Children.Add(l); g.Children.Add(r);
			l.Children.Add(Head(fell != null ? "What were you doing? (optional)" : "What happened, and where?"));
			Border sb = new Border { CornerRadius = new CornerRadius(4), Background = Paint.VGrad(0x0E2630, 0x0A1E27), BorderBrush = Paint.Line, BorderThickness = new Thickness(1), Height = 178, Margin = new Thickness(0, 8, 0, 0) }; TextBox tb = new TextBox { Background = Brushes.Transparent, Foreground = Paint.Text, CaretBrush = Paint.Text, BorderThickness = new Thickness(0), TextWrapping = TextWrapping.Wrap, AcceptsReturn = true, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Margin = new Thickness(12, 8, 12, 8), FontSize = 14, MaxLength = 4000 }; sb.Child = tb; l.Children.Add(sb);
			Squash logs = new Squash("Add the log files", true) { Margin = new Thickness(0, 26, 0, 0) }; r.Children.Add(logs); r.Children.Add(Gap(Wrap("They hold what the game and the converter did, your settings, graphics card and Windows version. Your Windows name and the name of your PC are taken out.", 12.5, Paint.Dim), 10));
			TextBlock msg = Paint.T("", 13, Paint.Teal); msg.Margin = new Thickness(18, 0, 0, 0); msg.VerticalAlignment = VerticalAlignment.Center; msg.TextWrapping = TextWrapping.Wrap; msg.MaxWidth = 350; StackPanel row = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 16, 0, 0) }; Hold send = new Hold("Send", 150, 42, 150, true) { Asks = false }; send.Rest("Send", false); row.Children.Add(send);
			Plate save = Plate.Of("Save to Desktop", 160); save.Margin = new Thickness(14, 0, 0, 0); row.Children.Add(save); row.Children.Add(msg); d.Body.Children.Add(row);
			send.Done += delegate { string txt = tb.Text.Trim(); if (txt == "" && more == "") { msg.Foreground = Paint.Dim; msg.Text = "Write a few words first."; return; } Hand(d, send, msg, kind, txt, more, logs.IsChecked == true, delegate { tb.Clear(); more = ""; kind = "issue"; if (fell == null) fault = ""; DispatcherTimer q = new DispatcherTimer { Interval = TimeSpan.FromSeconds(1.8) }; q.Tick += delegate { q.Stop(); try { d.Close(); } catch (Exception) { } }; q.Start(); }); };
			save.Click += delegate
			{
				save.IsEnabled = false; msg.Foreground = Paint.Teal; msg.Text = "Collecting the logs \u2026"; string zip = IOPath.Combine(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), "RDSE-report-" + DateTime.Now.ToString("yyyyMMdd-HHmmss") + ".zip"), about = About(to) + "\r\n" + tb.Text + "\r\n\r\n" + more;
				ThreadPool.QueueUserWorkItem(delegate { string err = null; try { Reports.Pack(to, zip, about); } catch (Exception e) { err = e.Message; } Dispatcher.BeginInvoke((Action)delegate { save.IsEnabled = true; msg.Foreground = err == null ? Paint.Good : Paint.Bad; msg.Text = err == null ? "Saved on your Desktop as " + IOPath.GetFileName(zip) + "." : "That did not work: " + err; }); });
			};
			d.Open();
		}
		void After()
		{
			if (Shot != null) return; DispatcherTimer q = new DispatcherTimer { Interval = TimeSpan.FromSeconds(1.2) }; q.Tick += delegate { q.Stop(); if (patching || asking) return; ThreadPool.QueueUserWorkItem(delegate { Fall x = Reports.Last(to); if (x == null) return; Dispatcher.BeginInvoke((Action)delegate { if (patching || asking) return; asking = true; Reports.Seen(to, x); Report(x); }); }); }; q.Start();
		}
		void Here()
		{
			if (Shot != null) return; Action go = delegate
			{
				if (away) return; string token = acct.Token; if (string.IsNullOrEmpty(token)) return; string ver = DsHome.Version(to);
				ThreadPool.QueueUserWorkItem(delegate { if (Reports.Ping(token, "launcher", ver) != 401) return; Thread.Sleep(4000); if (Reports.Ping(token, "launcher", ver) != 401) return; Dispatcher.BeginInvoke((Action)delegate { if (patching || acct.Token != token) return; acct.Token = ""; acct.Save(to); news.Text = "You were signed out by the server. Sign in again to get updates."; }); });
			};
			DispatcherTimer t = new DispatcherTimer { Interval = TimeSpan.FromSeconds(45) }; t.Tick += delegate { go(); }; t.Start(); here = go; go(); string mine0 = acct.Token; if (string.IsNullOrEmpty(mine0)) return;
			ThreadPool.QueueUserWorkItem(delegate { Dictionary<string, object> o; if (AuthClient.Post("verify", null, mine0, out o) != 200) return; Thread.Sleep(1500); Dispatcher.BeginInvoke((Action)delegate { if (acct.Token != mine0) return; if (AuthClient.Get(o, "name") != acct.Name) Got(o); object safe; if (!o.TryGetValue("safe", out safe) || !(safe is bool) || (bool)safe || asking || drawer.Cur != home) return; SignIn(null, true); }); });
		}
		void Pump(double sec) { DateTime e = DateTime.UtcNow.AddSeconds(sec); while (DateTime.UtcNow < e) { DispatcherFrame fr = new DispatcherFrame(); Dispatcher.BeginInvoke(DispatcherPriority.Background, (Action)(() => fr.Continue = false)); Dispatcher.PushFrame(fr); Thread.Sleep(8); } }
		public string Shot;
		public void Snap()
		{
			WindowStartupLocation = WindowStartupLocation.Manual; Left = -20000; Top = -20000; ShowInTaskbar = false; ShowActivated = false; Show();
			for (int i = 0; i < 120; ++i) { DispatcherFrame fr = new DispatcherFrame(); Dispatcher.BeginInvoke(DispatcherPriority.Background, (Action)(() => fr.Continue = false)); Dispatcher.PushFrame(fr); Thread.Sleep(8); }
			string f = IOPath.GetFileNameWithoutExtension(Shot); if (f.Contains("classes")) Go(1); else if (f.Contains("items")) Go(2); Clock.Run(1.5); UpdateLayout();
			System.Text.RegularExpressions.Match mid = System.Text.RegularExpressions.Regex.Match(f, "mid(\\d+)"); if (f.Contains("then")) { Backup(); Clock.Run(1.5); UpdateLayout(); }
			if (f.Contains("fell")) Report(new Fall { Detail = "x" }); else if (f.Contains("report")) Report(null); else if (f.Contains("backup")) Backup(); else if (f.Contains("features")) Features(); else if (f.Contains("settings")) Settings(); else if (f.Contains("together")) Together(pals); else if (f.Contains("patch")) { Pump(1); StartUpdate(); Pump(2.6); } else if (f.Contains("chat")) { Pump(2.5); social.Go(f.Contains("friends") ? 1 : f.Contains("private") ? 2 : 0); System.Text.RegularExpressions.Match w = System.Text.RegularExpressions.Regex.Match(f, "(who|with)_(\\w+?)_"); if (w.Success) { if (w.Groups[1].Value == "who") social.Profile(w.Groups[2].Value); else social.Chat(w.Groups[2].Value); } if (f.Contains("fold")) Show_(false); if (f.Contains("open")) Show_(true); if (f.Contains("leave")) { string k0 = acct.Token; acct.Token = ""; social.Nudge(); Pump(1); if (f.Contains("again")) { acct.Token = k0; social.Nudge(); Pump(4); } } w = System.Text.RegularExpressions.Regex.Match(f, "(say|flag|add)=(.*?)="); if (w.Success) { Pump(1); social.Try(w.Groups[1].Value, w.Groups[2].Value); } Pump(1.5); } else if (f.Contains("account")) CharMenu(); else if (f.Contains("signin")) SignIn(null); else if (f.Contains("gate")) { Sheet z = Page("Create an account", me); Gate g = new Gate(z.Body, "", ""); g.Demo(f); z.Open(); }
			if (!mid.Success) for (int i = 0; i < 40; ++i) { DispatcherFrame fr = new DispatcherFrame(); Dispatcher.BeginInvoke(DispatcherPriority.Background, (Action)(() => fr.Continue = false)); Dispatcher.PushFrame(fr); Thread.Sleep(8); }
			Clock.Run(mid.Success ? int.Parse(mid.Groups[1].Value) / 1000.0 : 1.5); UpdateLayout(); Grid rt = (Grid)Content; RenderTargetBitmap b = new RenderTargetBitmap((int)(rt.ActualWidth * 1.4), (int)(rt.ActualHeight * 1.4), 134, 134, PixelFormats.Pbgra32); b.Render(rt); PngBitmapEncoder p = new PngBitmapEncoder(); p.Frames.Add(BitmapFrame.Create(b)); using (FileStream fs = File.Create(Shot)) p.Save(fs); Close();
		}
	}

	class DsDialog : System.Windows.Window
	{
		public readonly StackPanel Body = new StackPanel();
		public DsDialog(System.Windows.Window owner, string title, double w, double h)
		{
			Owner = owner; Title = title; Width = w; Height = h; WindowStyle = WindowStyle.None; ResizeMode = ResizeMode.NoResize; WindowStartupLocation = WindowStartupLocation.CenterOwner; AllowsTransparency = false; Background = Paint.Back; FontFamily = new FontFamily("Segoe UI Variable Display, Segoe UI"); UseLayoutRounding = true;
			Resources.Add(typeof(ScrollBar), Paint.ScrollStyle());
			Grid root = new Grid { Background = Paint.VGrad(0x0E1C28, 0x0A141E) }; Content = root; root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(50) }); root.RowDefinitions.Add(new RowDefinition { Height = new GridLength(2) }); root.RowDefinitions.Add(new RowDefinition());
			Border bar = new Border { Background = Paint.VGrad(0x10212B, 0x0B1822) }; root.Children.Add(bar); bar.MouseLeftButtonDown += delegate { try { DragMove(); } catch (Exception) { } };
			Grid bg = new Grid { Margin = new Thickness(22, 0, 8, 0) }; bar.Child = bg;
			TextBlock t = Paint.T(title, 16, Paint.Gold, true); t.FontFamily = new FontFamily(new Uri("file:///" + IOPath.Combine(IOPath.GetTempPath(), "rdse_fonts").Replace('\\', '/') + "/"), "./#Cinzel"); t.VerticalAlignment = VerticalAlignment.Center; bg.Children.Add(t);
			Plate x = new Plate { Width = 40, Height = 40, Rest = Brushes.Transparent, Over = Paint.Inner, Edge = Brushes.Transparent, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Center }; x.Face.Child = new WpfPath { Data = Geometry.Parse("M 0,0 L 10,10 M 10,0 L 0,10"), Stroke = Paint.Dim, StrokeThickness = 1.4, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center }; x.Click += delegate { Close(); }; bg.Children.Add(x);
			Border line = new Border { Background = Paint.Gold, Effect = Paint.Shadow(8, 0, 0.5, 0xC8AA6E) }; Grid.SetRow(line, 1); root.Children.Add(line);
			ScrollViewer sv = new ScrollViewer { Content = Body, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Margin = new Thickness(26, 20, 18, 20) }; Grid.SetRow(sv, 2); root.Children.Add(sv);
			PreviewKeyDown += delegate (object se, KeyEventArgs ev) { if (ev.Key == Key.Escape) Close(); };
		}
	}
	class Gate
	{
		readonly Panel host; string token, name; TextBlock msg; Action enter; public Action<Dictionary<string, object>> Got; public Action End;
		public Gate(Panel p, string t, string n) { host = p; token = t; name = n; host.PreviewKeyDown += delegate (object se, KeyEventArgs ev) { if (ev.Key == Key.Enter && enter != null && !(ev.OriginalSource is ButtonBase)) { ev.Handled = true; enter(); } }; }
		static TextBlock Words(string s, double size, Brush c) { TextBlock t = Paint.T(s, size, c); t.TextWrapping = TextWrapping.Wrap; t.LineHeight = Math.Round(size * 1.45); return t; }
		static TextBlock Head(string s) { TextBlock t = Paint.T(s, 14.5, Paint.Gold, true); t.FontFamily = new FontFamily(new Uri("file:///" + IOPath.Combine(IOPath.GetTempPath(), "rdse_fonts").Replace('\\', '/') + "/"), "./#Cinzel"); return t; }
		static T Gap<T>(T e, double top) where T : FrameworkElement { e.Margin = new Thickness(0, top, 0, 0); return e; }
		static Border Frame(FrameworkElement e) { return new Border { CornerRadius = new CornerRadius(4), Background = Paint.VGrad(0x0E2630, 0x0A1E27), BorderBrush = Paint.Line, BorderThickness = new Thickness(1), Height = 38, Margin = new Thickness(0, 5, 0, 0), Child = e }; }
		public static Border Box(out TextBox t) { t = new TextBox { Background = Brushes.Transparent, Foreground = Paint.Text, CaretBrush = Paint.Text, BorderThickness = new Thickness(0), VerticalContentAlignment = VerticalAlignment.Center, Margin = new Thickness(12, 0, 10, 0), FontSize = 14.5, MaxLength = 128 }; return Frame(t); }
		TextBox Line(Panel p, string label, double top, string auto) { TextBox t; Border b = Box(out t); p.Children.Add(Gap(Paint.T(label, 11.5, Paint.Gold, true), top)); p.Children.Add(b); System.Windows.Automation.AutomationProperties.SetName(t, auto); return t; }
		PasswordBox Secret(Panel p, string label, double top, string auto) { PasswordBox t = new PasswordBox { Background = Brushes.Transparent, Foreground = Paint.Text, CaretBrush = Paint.Text, BorderThickness = new Thickness(0), VerticalContentAlignment = VerticalAlignment.Center, Margin = new Thickness(12, 0, 10, 0), FontSize = 14.5, MaxLength = 128 }; p.Children.Add(Gap(Paint.T(label, 11.5, Paint.Gold, true), top)); p.Children.Add(Frame(t)); System.Windows.Automation.AutomationProperties.SetName(t, auto); return t; }
		StackPanel[] Two(double share)
		{
			host.Children.Clear(); enter = null; Grid g = new Grid(); g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(share, GridUnitType.Star) }); g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(45) }); g.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1 - share, GridUnitType.Star) });
			StackPanel l = new StackPanel(), r = new StackPanel(); Border line = new Border { Width = 1, Background = Paint.A(0.5, 0x1F4A54), HorizontalAlignment = HorizontalAlignment.Center }; Grid.SetColumn(line, 1); Grid.SetColumn(r, 2); g.Children.Add(l); g.Children.Add(line); g.Children.Add(r); host.Children.Add(g); msg = Words("", 13, Paint.Dim); return new[] { l, r };
		}
		Hold Main(string s, double w, Action a) { Hold h = new Hold(s, w, 40, w, true) { Asks = false, HorizontalAlignment = HorizontalAlignment.Left }; h.Rest(s, false); h.Done += a; enter = delegate { if (h.IsEnabled) a(); }; return h; }
		Plate Side(string s, double w, Action a) { Plate p = Plate.Of(s, w); p.HorizontalAlignment = HorizontalAlignment.Left; p.Click += delegate { a(); }; return p; }
		void Say(string s, Brush c) { msg.Foreground = c; msg.Text = s; }
		void Ask(string path, Dictionary<string, object> body, string wait, Hold h, Action<int, Dictionary<string, object>> then)
		{
			Say(wait, Paint.Teal); h.IsEnabled = false; TextBlock m = msg; string t = token; ThreadPool.QueueUserWorkItem(delegate { Dictionary<string, object> o; int c = AuthClient.Post(path, body, t, out o); host.Dispatcher.BeginInvoke((Action)delegate { h.IsEnabled = true; if (m != msg) return; if (c != 200) { Say(AuthClient.Why(c, o), Paint.Bad); if (AuthClient.Get(o, "error") == "expired") { if (token != "") Secure(); else New(); Say(AuthClient.Why(c, o), Paint.Bad); } return; } then(c, o); }); });
		}
		void Later(double s, Action a) { DispatcherTimer t = new DispatcherTimer { Interval = TimeSpan.FromSeconds(s) }; t.Tick += delegate { t.Stop(); a(); }; t.Start(); }
		public void In()
		{
			StackPanel[] c = Two(0.5); TextBox n = Line(c[0], "USERNAME", 0, "Username"); n.Text = name; PasswordBox p = Secret(c[0], "PASSWORD", 10, "Password"); TextBox k = null; Hold go = null; Action a = delegate
			{
				string code = k.Text.Trim(); if (n.Text.Trim() == "" || p.Password == "") { Say("Fill in your username and password.", Paint.Gold); return; } if (code == "") { Say("Now the 6-digit code from your phone.", Paint.Gold); k.Focus(); return; }
				Ask("signin", new Dictionary<string, object> { { "name", n.Text }, { "password", p.Password }, { "code", code } }, "Signing in \u2026", go, delegate (int s, Dictionary<string, object> o) { string left = AuthClient.Get(o, "left"); if (Got != null) Got(o); Say("Signed in as " + AuthClient.Get(o, "name") + "." + (left == "" ? "" : " You have " + left + " recovery codes left."), Paint.Good); go.IsEnabled = false; Later(left == "" ? 0.9 : 3, delegate { if (End != null) End(); }); });
			};
			c[0].Children.Add(Gap(Paint.T("CODE FROM YOUR PHONE", 11.5, Paint.Gold, true), 10)); Grid row = new Grid(); row.ColumnDefinitions.Add(new ColumnDefinition()); row.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto }); Border kb = Box(out k); System.Windows.Automation.AutomationProperties.SetName(k, "Code"); row.Children.Add(kb); go = Main("Sign in", 130, a); go.Margin = new Thickness(14, 4, 0, 0); Grid.SetColumn(go, 1); row.Children.Add(go); c[0].Children.Add(row); c[0].Children.Add(Gap(msg, 10));
			c[1].Children.Add(Head("New here?")); c[1].Children.Add(Gap(Words("Create an account. You need a free authenticator app on your phone, for example Google Authenticator or Microsoft Authenticator.", 13, Paint.Dim), 6)); c[1].Children.Add(Gap(Side("Create account", 160, New), 12));
			c[1].Children.Add(Gap(Head("Still have an access key?"), 22)); c[1].Children.Add(Gap(Words("Keys are going away. Use yours one last time and choose a password. Your account stays the same.", 13, Paint.Dim), 6)); c[1].Children.Add(Gap(Side("Use my access key", 170, Old), 12));
		}
		void Old()
		{
			StackPanel[] c = Two(0.5); TextBox k = Line(c[0], "ACCESS KEY", 0, "Access key"); Hold go = null; go = Main("Continue", 140, delegate { if (k.Text.Trim() == "") { Say("Paste your access key first.", Paint.Gold); return; } Ask("login", new Dictionary<string, object> { { "key", k.Text.Trim() } }, "Looking for your account \u2026", go, delegate (int s, Dictionary<string, object> o) { token = AuthClient.Get(o, "token"); name = AuthClient.Get(o, "name"); if (Got != null) Got(o); Secure(); }); }); go.Margin = new Thickness(0, 16, 0, 0); c[0].Children.Add(go); c[0].Children.Add(Gap(msg, 10));
			c[1].Children.Add(Words("After this you sign in with your username, your password and a code from your phone. The key stops working then.", 13, Paint.Dim)); c[1].Children.Add(Gap(Side("Back", 110, In), 14));
		}
		public void New() { Pick(false); }
		public void Secure() { Pick(true); }
		void Pick(bool own)
		{
			StackPanel[] c = Two(0.5); TextBox n = Line(c[0], "USERNAME", 0, "Username"); n.Text = name; PasswordBox p = Secret(c[0], "PASSWORD", 10, "Password"), q = Secret(c[0], "PASSWORD AGAIN", 10, "Password again"); Hold go = null; go = Main("Next", 130, delegate
			{
				if (n.Text.Trim() == "" || p.Password == "") { Say("Choose a username and a password.", Paint.Gold); return; } if (p.Password != q.Password) { Say("The two passwords are not the same.", Paint.Gold); return; } name = n.Text.Trim();
				Ask(own ? "secure" : "signup", new Dictionary<string, object> { { "name", name }, { "password", p.Password } }, "One moment \u2026", go, delegate (int s, Dictionary<string, object> o) { Phone(o); });
			});
			go.Margin = new Thickness(0, 14, 0, 0); c[0].Children.Add(go); c[0].Children.Add(Gap(msg, 10));
			c[1].Children.Add(Head(own ? "Why?" : "How it works")); foreach (string t in own ? new[] { "Your account gets a password and a code from your phone. Nobody can use it without both.", "The old access key stops working.", "Your name, characters and files stay." } : new[] { "Every username exists only once.", "The password has at least 8 characters.", "Then you scan a picture with your authenticator app. It shows a new 6-digit code every 30 seconds." }) c[1].Children.Add(Gap(Words("\u2022  " + t, 13, Paint.Text), 8)); if (!own) c[1].Children.Add(Gap(Side("I have an account", 160, In), 18));
		}
		void Phone(Dictionary<string, object> o)
		{
			StackPanel[] c = Two(0.36); List<string> rows = new List<string>(); foreach (object x in (System.Collections.IEnumerable)o["qr"]) rows.Add(Convert.ToString(x)); int m = rows.Count, z = Math.Max(3, 208 / (m + 8)); DrawingGroup d = new DrawingGroup(); using (DrawingContext k0 = d.Open()) { k0.DrawRectangle(Brushes.White, null, new Rect(0, 0, m + 8, m + 8)); for (int y = 0; y < m; ++y) for (int x = 0; x < m; ++x) if (rows[y][x] == '1') { int e = x; while (e + 1 < m && rows[y][e + 1] == '1') ++e; k0.DrawRectangle(Brushes.Black, null, new Rect(x + 4, y + 4, e - x + 1, 1)); x = e; } }
			Image im = new Image { Source = new DrawingImage(d), Width = z * (m + 8), Height = z * (m + 8), HorizontalAlignment = HorizontalAlignment.Center, Stretch = Stretch.Fill }; RenderOptions.SetEdgeMode(im, EdgeMode.Aliased); c[0].Children.Add(im); string sec = AuthClient.Get(o, "secret"), four = System.Text.RegularExpressions.Regex.Replace(sec, ".{4}(?!$)", "$0 ");
			c[1].Children.Add(Head("Scan this with your authenticator app")); c[1].Children.Add(Gap(Words("Open the app on your phone, press + and point the camera at the picture. No camera? Type this in:", 13, Paint.Dim), 6)); TextBox st = new TextBox { Text = four, IsReadOnly = true, TextWrapping = TextWrapping.Wrap, Background = Brushes.Transparent, Foreground = Paint.TealUp, BorderThickness = new Thickness(0), FontFamily = new FontFamily("Consolas"), FontSize = 13, Margin = new Thickness(-2, 5, 0, 0) }; System.Windows.Automation.AutomationProperties.SetName(st, "Setup text"); c[1].Children.Add(st);
			c[1].Children.Add(Gap(Paint.T("THE 6 DIGITS IT SHOWS NOW", 11.5, Paint.Gold, true), 14)); TextBox k; Grid row = new Grid(); row.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(150) }); row.ColumnDefinitions.Add(new ColumnDefinition()); row.Children.Add(Box(out k)); System.Windows.Automation.AutomationProperties.SetName(k, "Code"); k.FontSize = 17; Hold go = null;
			go = Main("Confirm", 130, delegate { if (k.Text.Trim() == "") { Say("Type the 6 digits from your phone.", Paint.Gold); return; } Ask("confirm", new Dictionary<string, object> { { "ticket", AuthClient.Get(o, "ticket") }, { "code", k.Text } }, "Checking \u2026", go, delegate (int s, Dictionary<string, object> b) { token = AuthClient.Get(b, "token"); if (Got != null) Got(b); Keep(b); }); }); go.Margin = new Thickness(14, 4, 0, 0); Grid.SetColumn(go, 1); row.Children.Add(go); c[1].Children.Add(row); c[1].Children.Add(Gap(msg, 10)); Later(0.1, delegate { k.Focus(); });
		}
		void Keep(Dictionary<string, object> o)
		{
			StackPanel[] c = Two(0.42); List<string> l = new List<string>(); foreach (object x in (System.Collections.IEnumerable)o["recovery"]) l.Add(Convert.ToString(x)); string who = AuthClient.Get(o, "name"), all = "RDSE recovery codes for " + who + "\r\nEach one works once instead of the code from your phone.\r\n\r\n" + string.Join("\r\n", l) + "\r\n"; string two = ""; for (int i = 0; i < l.Count; i += 2) two += l[i] + "    " + (i + 1 < l.Count ? l[i + 1] : "") + (i + 2 < l.Count ? "\n" : "");
			c[0].Children.Add(Head("Your recovery codes")); TextBox t = new TextBox { Text = two, IsReadOnly = true, Background = Brushes.Transparent, Foreground = Paint.TealUp, BorderThickness = new Thickness(0), FontFamily = new FontFamily("Consolas"), FontSize = 15.5, Margin = new Thickness(-2, 12, 0, 0) }; System.Windows.Automation.AutomationProperties.SetName(t, "Recovery codes"); c[0].Children.Add(t);
			StackPanel row = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 16, 0, 0) }; row.Children.Add(Side("Copy", 90, delegate { try { Clipboard.SetText(all); Say("Copied.", Paint.Good); } catch (Exception) { Say("Copying did not work. Please write them down.", Paint.Bad); } })); Plate sv = Side("Save as a file", 130, delegate { using (System.Windows.Forms.SaveFileDialog f = new System.Windows.Forms.SaveFileDialog { FileName = "RDSE recovery codes.txt", Filter = "Text|*.txt" }) if (f.ShowDialog() == System.Windows.Forms.DialogResult.OK) try { File.WriteAllText(f.FileName, all); Say("Saved.", Paint.Good); } catch (Exception x) { Say(x.Message, Paint.Bad); } }); sv.Margin = new Thickness(12, 0, 0, 0); row.Children.Add(sv); c[0].Children.Add(row);
			c[1].Children.Add(Head("Welcome, " + who)); c[1].Children.Add(Gap(Words("Your account is ready and this PC is signed in.", 14, Paint.Text), 8)); c[1].Children.Add(Gap(Words("If you lose your phone, each of these codes lets you in once. They are shown only now. Keep them somewhere safe, not only on this PC.", 13, Paint.Dim), 8)); Hold go = Main("I have kept them", 190, delegate { if (End != null) End(); }); go.Margin = new Thickness(0, 18, 0, 0); c[1].Children.Add(go); c[1].Children.Add(Gap(msg, 10));
		}
		public void Demo(string f)
		{
			if (f.Contains("new")) New(); if (f.Contains("safe")) { name = "Player One"; Secure(); } if (f.Contains("old")) Old(); if (f.Contains("keep")) Keep(new Dictionary<string, object> { { "name", "Player One" }, { "recovery", new object[] { "abcde-fghjk", "mnpqr-stuvw", "xyz23-45678", "9abcd-efghj", "kmnpq-rstuv", "wxyz2-34567", "89abc-defgh", "jkmnp-qrstu" } } });
			if (f.Contains("phone")) { List<object> q = new List<object>(); Random x = new Random(3); for (int y = 0; y < 41; ++y) { string l = ""; for (int k = 0; k < 41; ++k) l += x.Next(2); q.Add(l); } Phone(new Dictionary<string, object> { { "secret", "GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ" }, { "qr", q }, { "ticket", "" } }); }
		}
	}

	class Sheet
	{
		readonly Drawer host; public readonly StackPanel Body = new StackPanel(); public readonly Grid Face = new Grid(); public readonly FrameworkElement From; public Sheet Back; public bool Keeps, Gone, Done; public event EventHandler Closed;
		public Sheet(Drawer h, string title, FrameworkElement from, bool stays)
		{
			host = h; From = from; Face.RowDefinitions.Add(new RowDefinition { Height = GridLength.Auto }); Face.RowDefinitions.Add(new RowDefinition());
			Grid head = new Grid { Margin = new Thickness(22, 15, 12, 0), MinHeight = 28 }; TextBlock t = Paint.T(title, 17, Paint.Gold, true); t.FontFamily = new FontFamily(new Uri("file:///" + IOPath.Combine(IOPath.GetTempPath(), "rdse_fonts").Replace('\\', '/') + "/"), "./#Cinzel"); t.VerticalAlignment = VerticalAlignment.Center; head.Children.Add(t); Face.Children.Add(head);
			if (!stays) { Plate x = new Plate { Width = 34, Height = 28, Focusable = false, Rest = Brushes.Transparent, Over = Paint.Inner, Edge = Brushes.Transparent, HorizontalAlignment = HorizontalAlignment.Right, ToolTip = "Back to the patch notes (Esc)" }; System.Windows.Automation.AutomationProperties.SetName(x, "Back"); x.Face.Child = new WpfPath { Data = Geometry.Parse("M 7,0 L 0,7 L 7,14 M 0,7 L 16,7"), Stroke = Paint.Dim, StrokeThickness = 1.6, StrokeLineJoin = PenLineJoin.Round, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center }; x.Click += delegate { Close(); }; head.Children.Add(x); }
			ScrollViewer sv = new ScrollViewer { Content = Body, VerticalScrollBarVisibility = ScrollBarVisibility.Auto, Focusable = false, Margin = new Thickness(22, 10, 10, 14), Padding = new Thickness(0, 0, 10, 0) }; Grid.SetRow(sv, 1); Face.Children.Add(sv);
		}
		public void Open() { host.Show(this); }
		public void Close() { host.Leave(this); }
		public void End() { if (Gone) return; Gone = true; if (Closed != null) Closed(this, EventArgs.Empty); }
	}

	class Drawer : Canvas
	{
		readonly FrameworkElement seat; readonly Canvas inner = new Canvas { ClipToBounds = true }; readonly Border shade = new Border { CornerRadius = new CornerRadius(4), Background = Paint.A(0.78, 0x0A1822), Effect = Paint.Shadow(22, 5, 0.5), IsHitTestVisible = false }, frame = new Border { CornerRadius = new CornerRadius(4), BorderThickness = new Thickness(1) };
		readonly Dictionary<FrameworkElement, Rect> spots = new Dictionary<FrameworkElement, Rect>(); Sheet next; double p; int way; Rect sat; public Sheet Cur, Home; public Action<FrameworkElement> Lit; public Action<FrameworkElement, double> Kick;
		public Drawer(FrameworkElement place) { seat = place; ClipToBounds = true; frame.Child = inner; Children.Add(shade); Children.Add(frame); Clock.Beat += Step; }
		public void Show(Sheet s) { if (s.Gone) return; if (s == Cur) { next = null; if (way < 0) way = 1; Clock.Wake(); return; } next = s; Clock.Wake(); if (Cur == null) Take(); else way = -1; }
		public void Leave(Sheet s) { if (s == null || s == Home) return; s.Done = true; Sheet to = s.Back != null && !s.Back.Gone ? s.Back : Home; if (s == Cur) Show(to); else { if (next == s) Show(to); s.End(); } }
		public void Flush() { if (Cur != null) Cur.End(); }
		void Take()
		{
			Sheet old = Cur; if (old != null) { inner.Children.Remove(old.Face); if (Kick != null) Kick(old.From, -150); } Cur = next; next = null; p = 0; way = 1; inner.Children.Add(Cur.Face); if (Lit != null) Lit(Cur.From); if (Kick != null && old != null) Kick(Cur.From, 130);
			if (old != null && old != Home && (old.Done || !old.Keeps && Cur.Back != old)) old.End();
		}
		void Step(double dt)
		{
			if (!IsVisible) return;
			if (way != 0) { Clock.Wake(0.25); p += Clock.Moves ? way * dt / (way > 0 ? 0.46 : 0.28) : way; if (p <= 0 && way < 0) Take(); else if (p >= 1) { p = 1; way = 0; if (Cur != Home) try { Cur.Body.MoveFocus(new TraversalRequest(FocusNavigationDirection.First)); } catch (Exception) { } } Place(); }
			else { Point o = seat.TranslatePoint(new Point(0, 0), this); if (sat != new Rect(o, seat.RenderSize)) Place(); }
		}
		Rect Spot(FrameworkElement f) { Rect r; try { if (PresentationSource.FromVisual(f) != null) spots[f] = f.TransformToVisual(this).TransformBounds(new Rect(0, 0, f.ActualWidth, f.ActualHeight)); } catch (Exception) { } return spots.TryGetValue(f, out r) ? r : new Rect(0, 0, 20, 60); }
		static double Soft(double x) { x = Math.Max(0, Math.Min(1, x)); return x * x * (3 - 2 * x); }
		static double Mix(double a, double b, double x) { return a + (b - a) * x; }
		void Place()
		{
			if (Cur == null || seat.ActualWidth < 10) return; Point o = seat.TranslatePoint(new Point(0, 0), this); sat = new Rect(o, seat.RenderSize); Rect b = Spot(Cur.From); bool down = b.Bottom < 8; double e = 1 - Math.Pow(1 - p, 3), late = Soft((p - 0.38) / 0.62), wide = Soft(p / 0.85), l, t, r, q;
			if (down) { l = Mix(b.Left, sat.Left, wide); r = Mix(b.Right, sat.Right, wide); t = Mix(-8, sat.Top, late); q = Mix(-6, sat.Bottom, e); }
			else { double s = b.Right - 14; l = Mix(s, sat.Left, late); r = Mix(s + 2, sat.Right, e); t = Mix(b.Top + 3, sat.Top, wide); q = Mix(b.Bottom - 3, sat.Bottom, wide); }
			double w = Math.Max(2, r - l), h = Math.Max(2, q - t); foreach (Border x in new[] { shade, frame }) { SetLeft(x, l); SetTop(x, t); x.Width = w; x.Height = h; }
			frame.BorderBrush = way != 0 ? Paint.Teal : Paint.A(0.55, 0x1F4A54); Cur.Face.Width = sat.Width - 2; Cur.Face.Height = sat.Height - 2; Cur.Face.Opacity = Math.Max(0, Math.Min(1, (p - 0.1) / 0.45)); SetLeft(Cur.Face, down ? sat.Left - l : r - sat.Width - l); SetTop(Cur.Face, down ? q - sat.Height - t : (h - sat.Height) / 2);
		}
	}
}
