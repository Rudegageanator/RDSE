using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using Path = System.Windows.Shapes.Path;
using System.Runtime.InteropServices;
using System.Security.AccessControl;
using System.Security.Cryptography;
using System.Security.Principal;
using System.Threading;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Media.Imaging;
using System.Windows.Shapes;
using System.Windows.Threading;
using IOPath = System.IO.Path;

namespace DsPack
{
	class Owner : System.Windows.Forms.IWin32Window { readonly IntPtr h; public Owner(System.Windows.Window w) { h = new WindowInteropHelper(w).Handle; } public IntPtr Handle { get { return h; } } }

	static class Rights
	{
		static bool Try(string f) { try { Directory.CreateDirectory(f); string t = IOPath.Combine(f, "write test.tmp"); File.WriteAllText(t, ""); File.Delete(t); return true; } catch (UnauthorizedAccessException) { return false; } }
		public static void Ensure(string to)
		{
			string f = IOPath.GetFullPath(to); if (Try(f)) return; int r;
			try { using (Process p = Process.Start(new ProcessStartInfo(System.Windows.Forms.Application.ExecutablePath, "/prepare=\"" + f.TrimEnd('\\') + "\" /for=" + WindowsIdentity.GetCurrent().User.Value) { UseShellExecute = true, Verb = "runas" })) { p.WaitForExit(); r = p.ExitCode; } }
			catch (System.ComponentModel.Win32Exception) { throw new Plain("Windows' permission is needed to install to " + f + ". Say Yes when Windows asks, or choose a folder outside Program Files, for example C:\\Games\\" + Work.Name + "."); }
			if (r != 0 || !Try(f)) throw new Plain("The folder " + f + " could not be prepared. Choose another one, for example C:\\Games\\" + Work.Name + ".");
		}

		public static int Prepare(string f, string sid)
		{
			try
			{
				f = IOPath.GetFullPath(f).TrimEnd('\\'); if (!string.Equals(IOPath.GetFileName(f), Work.Name, StringComparison.OrdinalIgnoreCase)) return 2; SecurityIdentifier who = new SecurityIdentifier(sid); if (!who.IsAccountSid()) return 2;
				if (Directory.Exists(f) && Directory.GetFileSystemEntries(f).Length > 0 && !Work.Installed(f)) return 2; for (string d = f; d != null; d = IOPath.GetDirectoryName(d)) if (Directory.Exists(d) && IOPath.GetPathRoot(d) != d && (File.GetAttributes(d) & FileAttributes.ReparsePoint) != 0) return 2;
				DirectoryInfo i = Directory.CreateDirectory(f); DirectorySecurity s = i.GetAccessControl(); s.AddAccessRule(new FileSystemAccessRule(who, FileSystemRights.Modify, InheritanceFlags.ContainerInherit | InheritanceFlags.ObjectInherit, PropagationFlags.None, AccessControlType.Allow)); i.SetAccessControl(s); return 0;
			}
			catch (Exception) { return 1; }
		}
	}

	static class Calm
	{
		[DllImport("kernel32.dll")] static extern uint SetThreadExecutionState(uint f);
		[DllImport("kernel32.dll")] static extern IntPtr GetCurrentProcess();
		[DllImport("kernel32.dll")] static extern bool SetProcessInformation(IntPtr h, int what, uint[] state, int size);
		[DllImport("kernel32.dll")] static extern bool SetProcessWorkingSetSizeEx(IntPtr h, IntPtr least, IntPtr most, uint how);
		[DllImport("user32.dll")] public static extern bool DestroyIcon(IntPtr h);
		public static void Begin()
		{
			try { SetThreadExecutionState(0x80000001); } catch (Exception) { }
			try { SetProcessInformation(GetCurrentProcess(), 4, new uint[] { 1, 1, 0 }, 12); } catch (Exception) { }
			try { SetProcessWorkingSetSizeEx(GetCurrentProcess(), new IntPtr(96L << 20), new IntPtr(2048L << 20), 9); } catch (Exception) { }
			try { Thread.CurrentThread.Priority = ThreadPriority.AboveNormal; } catch (Exception) { }
		}
		public static void End() { try { SetThreadExecutionState(0x80000000); } catch (Exception) { } try { Thread.CurrentThread.Priority = ThreadPriority.Normal; } catch (Exception) { } }
		public static bool Battery { get { try { return System.Windows.Forms.SystemInformation.PowerStatus.PowerLineStatus == System.Windows.Forms.PowerLineStatus.Offline; } catch (Exception) { return false; } } }
	}

	static class Tale
	{
		static readonly string[][] All = {
			new[] { "Unpacking", "Unpacking the installer", "Our own program files are copied into the folder you chose. None of the game's files are in this download, those come from your copy." },
			new[] { "Copying", "Copying the films", "The films are copied out of your game folder." },
			new[] { "Reading the game folder", "Reading your game folder", "The installer looks at what is there and plans the work. Your game files are only read, never changed." },
			new[] { "Building", "", "Walls, floors, stairs and props are read from your game files and put together the way the original places them." },
			new[] { "Surfaces and textures", "", "Stone, metal, cloth and skin: the pictures of every surface are unpacked and turned into a form your graphics card understands." },
			new[] { "Stored light", "", "The daylight and shade of every room is read point by point, so bright places are bright and dark corners stay dark. This is heavy work." },
			new[] { "Lamps and light", "", "Every torch, candle and lamp gets its place, its colour, its strength and its shadow." },
			new[] { "Fire, smoke and magic", "", "Flames, sparks, fog and spells are worked out bit by bit. This is the heaviest part, the processor is busy for a good while." },
			new[] { "Sounds and voices", "", "Music, footsteps, weapons and voices are unpacked and sorted to the places and moves they belong to." },
			new[] { "Characters", "", "Bodies, faces, clothes and all their movements are prepared: your own, the people of the Nexus and every enemy." },
			new[] { "Weapons and items", "", "Every weapon, shield, armour and item is made ready to be picked up and worn." },
			new[] { "Menus and texts", "", "The menus, the item pictures and all texts are put together." },
			new[] { "Ground and walls", "", "What you can stand on and what stops you: the invisible shapes of every floor, wall, door and ladder." },
			new[] { "Plants, water and sky", "", "Grass, trees, water and the sky of every world are prepared." },
			new[] { "Game rules and tables", "", "Damage, levels, item lists and the events of every world are read from the game's own tables." },
			new[] { "Preparing the launcher", "Preparing the launcher", "The launcher gets its pictures and its list of classes and items. Nearly done." },
			new[] { "Installing the Visual C++", "Installing a part of Windows", "The game needs Microsoft's Visual C++ runtime. Say Yes if Windows asks for permission." },
			new[] { "Finishing", "Finishing", "The last files are written and the shortcuts are made." },
			new[] { "Taking back", "Tidying up", "What was written is taken away again." } };
		public static string[] Of(string s)
		{
			if (s.StartsWith("Converting: ")) s = s.Substring(12);
			foreach (string[] a in All) if (s.StartsWith(a[0], StringComparison.Ordinal)) return new string[] { a[1] != "" ? a[1] : s.Replace(" - ", ": "), a[2] };
			return new string[] { "Converting your game files", "The files the game needs are made out of your own copy, on this computer." };
		}
		public static string Span(double s) { int m = Math.Max(1, (int)Math.Ceiling(s / 60)); return m < 60 ? m + " min" : m / 60 + " h " + (m % 60) + " min"; }
	}

	class Nook : System.Windows.Window
	{
		readonly TextBlock head = Paint.T("", 15, Paint.Text, true), part = Paint.T("", 13.5, Paint.Text), text = Paint.T("", 13, Paint.Dim), foot = Paint.T("", 12.5, Paint.Dim), much = Paint.T("", 15, Paint.Violet, true); readonly Border fill = new Border { Height = 6, Width = 0, CornerRadius = new CornerRadius(3), Background = Paint.Violet, HorizontalAlignment = HorizontalAlignment.Left };
		readonly DispatcherTimer t = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(400) }; DateTime until = DateTime.MinValue; bool pinned; public event Action Open; const double Wide = 316;
		public Nook()
		{
			Title = "Progress"; WindowStyle = WindowStyle.None; ResizeMode = ResizeMode.NoResize; ShowInTaskbar = false; ShowActivated = false; Topmost = true; Background = Paint.Panel; Width = 350; SizeToContent = SizeToContent.Height; WindowStartupLocation = WindowStartupLocation.Manual; Left = Top = -20000; FontFamily = new FontFamily("Segoe UI Variable Display, Segoe UI"); UseLayoutRounding = true; Cursor = Cursors.Hand;
			DockPanel top = new DockPanel { LastChildFill = false }; TextBlock x = Paint.T("\u2715", 13, Paint.Dim); x.Padding = new Thickness(10, 1, 2, 4); x.ToolTip = "Hide this box. It stays in the tray"; DockPanel.SetDock(x, Dock.Right); DockPanel.SetDock(much, Dock.Right); top.Children.Add(head); top.Children.Add(x); top.Children.Add(much);
			StackPanel p = new StackPanel { Margin = new Thickness(16, 12, 16, 14) }; Grid bar = new Grid { Height = 6, Margin = new Thickness(0, 10, 0, 10) }; bar.Children.Add(new Border { CornerRadius = new CornerRadius(3), Background = Paint.Line }); bar.Children.Add(fill); text.Margin = new Thickness(0, 4, 0, 0); foot.Margin = new Thickness(0, 6, 0, 0); part.TextWrapping = TextWrapping.NoWrap; part.TextTrimming = TextTrimming.CharacterEllipsis;
			p.Children.Add(top); p.Children.Add(bar); p.Children.Add(part); p.Children.Add(text); p.Children.Add(foot); Content = new Border { BorderBrush = Paint.Line, BorderThickness = new Thickness(1), Child = p };
			x.MouseLeftButtonUp += delegate(object s, MouseButtonEventArgs e) { e.Handled = true; pinned = false; until = DateTime.MinValue; Hide(); }; MouseLeftButtonUp += delegate { if (Open != null) Open(); }; SizeChanged += delegate { Put(); }; t.Tick += delegate { Look(); }; text.Visibility = Visibility.Collapsed;
		}
		void Put() { Rect w = SystemParameters.WorkArea; Left = w.Right - ActualWidth - 12; Top = w.Bottom - ActualHeight - 12; }
		void Look() { bool more = IsMouseOver || DateTime.Now < until; text.Visibility = more ? Visibility.Visible : Visibility.Collapsed; if (!more && !pinned && IsVisible) Hide(); }
		public void Pin() { pinned = true; Show(); Put(); t.Start(); }
		public void Hover() { until = DateTime.Now.AddSeconds(3); if (!IsVisible) { Show(); Put(); } t.Start(); Look(); }
		public void Away() { pinned = false; until = DateTime.MinValue; t.Stop(); Hide(); }
		public void Give(string title, double p, string what, string more, string under) { head.Text = title; much.Text = (int)(p * 100) + "%"; fill.Width = Wide * Math.Max(0, Math.Min(1, p)); part.Text = what; text.Text = more; foot.Text = under; }
	}

	class Perch
	{
		readonly System.Windows.Window w; readonly string open; System.Windows.Forms.NotifyIcon tray; Nook box; IntPtr icon; int at = -1; bool quiet; System.Windows.Forms.ToolStripItem progress, leave; public bool In;
		public Perch(System.Windows.Window window, string name) { w = window; open = name; }
		void Make()
		{
			if (tray != null) return; box = new Nook(); box.Open += Raise; tray = new System.Windows.Forms.NotifyIcon(); tray.MouseMove += delegate { if (!quiet) box.Hover(); }; tray.MouseClick += delegate(object s, System.Windows.Forms.MouseEventArgs e) { if (e.Button == System.Windows.Forms.MouseButtons.Left) Raise(); };
			System.Windows.Forms.ContextMenuStrip m = new System.Windows.Forms.ContextMenuStrip(); m.Items.Add(open, null, delegate { Raise(); }); progress = m.Items.Add("Show the progress box", null, delegate { box.Pin(); }); leave = m.Items.Add("Close the launcher", null, delegate { w.Close(); }); tray.ContextMenuStrip = m; Dial(0);
		}
		public void Quiet(string tip)
		{
			Make(); quiet = In = true; progress.Visible = false; leave.Visible = true; tray.Text = tip.Length > 63 ? tip.Substring(0, 63) : tip; at = -1; try { tray.Icon = System.Drawing.Icon.ExtractAssociatedIcon(System.Windows.Forms.Application.ExecutablePath); } catch (Exception) { }
			tray.Visible = true; w.Hide(); Clock.Stop();
		}
		public void Lower() { Make(); quiet = false; progress.Visible = true; leave.Visible = false; tray.Text = ""; Dial(0); In = true; tray.Visible = true; w.Hide(); box.Pin(); }
		public void Raise() { In = false; Clock.Start(); if (box != null) box.Away(); if (tray != null) tray.Visible = false; w.Show(); w.WindowState = WindowState.Normal; w.Activate(); }
		public void Pin() { if (In && !quiet) box.Pin(); }
		public void Give(string title, double p, string part, string text, string under) { if (!In || quiet) return; Dial((int)(p * 100)); box.Give(title, p, part, text, under); }
		public void Drop() { try { if (box != null) box.Close(); if (tray != null) { tray.Visible = false; tray.Dispose(); tray = null; } if (icon != IntPtr.Zero) Calm.DestroyIcon(icon); icon = IntPtr.Zero; } catch (Exception) { } }
		void Dial(int n)
		{
			if (tray == null || n == at) return; at = n;
			try
			{
				using (System.Drawing.Bitmap b = new System.Drawing.Bitmap(32, 32)) using (System.Drawing.Graphics g = System.Drawing.Graphics.FromImage(b)) using (System.Drawing.SolidBrush back_ = new System.Drawing.SolidBrush(System.Drawing.Color.FromArgb(14, 28, 40))) using (System.Drawing.Pen ring_ = new System.Drawing.Pen(System.Drawing.Color.FromArgb(60, 96, 108), 5)) using (System.Drawing.Pen full = new System.Drawing.Pen(System.Drawing.Color.FromArgb(91, 231, 239), 5))
				{
					g.SmoothingMode = System.Drawing.Drawing2D.SmoothingMode.AntiAlias; g.FillEllipse(back_, 1, 1, 30, 30); g.DrawEllipse(ring_, 4, 4, 24, 24); g.DrawArc(full, 4, 4, 24, 24, -90, Math.Max(4, 3.6f * n)); IntPtr was = icon; icon = b.GetHicon(); tray.Icon = System.Drawing.Icon.FromHandle(icon); if (was != IntPtr.Zero) Calm.DestroyIcon(was);
				}
			}
			catch (Exception) { try { if (tray.Icon == null) tray.Icon = System.Drawing.SystemIcons.Application; } catch (Exception) { } }
		}
	}

	class Tiles : Grid
	{
		public const double Tall = 74, Gap_ = 11, Broad = 238; readonly List<Plate> all = new List<Plate>(); readonly List<Path> signs = new List<Path>(), ticks = new List<Path>(); readonly List<TextBlock> words = new List<TextBlock>(); public int At, Far; public event Action<int> Chosen;
		public Tiles(string[] names, string[] draw)
		{
			Launcher.LoadFonts(); StackPanel g = new StackPanel(); Children.Add(g);
			for (int i = 0; i < names.Length; ++i)
			{
				int n = i; Plate p = new Plate { Width = Broad, Height = Tall, Rest = Brushes.Transparent, Over = Brushes.Transparent, Edge = Paint.Line, Margin = new Thickness(0, 0, 0, Gap_), HorizontalAlignment = HorizontalAlignment.Left, RenderTransformOrigin = new Point(0.5, 0.5), RenderTransform = new SkewTransform(-8, 0), Effect = Paint.Shadow(12, 3, 0.4) }; p.Face.CornerRadius = new CornerRadius(5); System.Windows.Automation.AutomationProperties.SetName(p, "Step " + (i + 1) + ": " + names[i]);
				Grid h = new Grid { ClipToBounds = true }; LinearGradientBrush b = new LinearGradientBrush(Paint.C(0x0B1A24), Paint.C(0x15394A), 0); b.Freeze(); h.Children.Add(new Border { Background = b, CornerRadius = new CornerRadius(4) });
				Path s = new Path { Data = Geometry.Parse(draw[i]), Width = 30, Height = 30, Stretch = Stretch.Uniform, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Center, Margin = new Thickness(0, 0, 22, 0) }; h.Children.Add(s);
				StackPanel t = new StackPanel { VerticalAlignment = VerticalAlignment.Center, HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(18, 0, 0, 2) }; TextBlock a = Paint.T("STEP " + (i + 1), 10.5, Paint.Teal, true), w = Paint.T(names[i], 17, Paint.Text, true); w.FontFamily = Launcher.Serif; a.Margin = new Thickness(0, 0, 0, 1); StackPanel top = new StackPanel { Orientation = Orientation.Horizontal }; Path k = new Path { Data = Geometry.Parse("M0,4 L3.5,7.5 L10,0"), Stroke = Paint.Good, StrokeThickness = 2, Margin = new Thickness(8, 3, 0, 0), VerticalAlignment = VerticalAlignment.Top, Visibility = Visibility.Collapsed }; top.Children.Add(a); top.Children.Add(k); t.Children.Add(top); t.Children.Add(w); h.Children.Add(t);
				p.Face.Child = h; p.Click += delegate { Go(n); }; p.MouseEnter += delegate { Dress(); }; p.MouseLeave += delegate { Dress(); }; g.Children.Add(p); all.Add(p); signs.Add(s); ticks.Add(k); words.Add(w);
			}
			Dress();
		}
		void Dress() { for (int i = 0; i < all.Count; ++i) { bool on = i == At; all[i].Edge = on ? Paint.Teal : all[i].IsMouseOver ? Paint.TealLo : Paint.Line; all[i].Dress(); signs[i].Fill = on ? Paint.TealUp : Paint.B(0x3B6473); words[i].Foreground = on ? Paint.Text : Paint.Dim; ticks[i].Visibility = i < Far ? Visibility.Visible : Visibility.Collapsed; } }
		public void Go(int n) { if (n < 0 || n >= all.Count) return; At = n; Far = Math.Max(Far, n); Dress(); if (Chosen != null) Chosen(n); }
		public void Allow(int n, bool b) { all[n].IsEnabled = b; }
	}

	class Face : System.Windows.Window
	{
		readonly Book book; readonly string data; readonly Grid root = new Grid(), stage = new Grid(); readonly List<FrameworkElement> pages = new List<FrameworkElement>(); readonly Menu_ menu = new Menu_(); readonly Soul heart = new Soul();
		readonly Tiles steps = new Tiles(new string[] { "Game files", "Install folder", "Options", "Install" }, new string[] { "M1,3 L7,3 L9,5.5 L17,5.5 L17,15.5 L1,15.5 Z", "M2,2 L16,2 L16,8 L2,8 Z M2,10 L16,10 L16,16 L2,16 Z M12,4 L14,4 L14,6 L12,6 Z M12,12 L14,12 L14,14 L12,14 Z", "M1,4 L10,4 L10,2 L13,2 L13,4 L17,4 L17,6 L13,6 L13,8 L10,8 L10,6 L1,6 Z M1,12 L4,12 L4,10 L7,10 L7,12 L17,12 L17,14 L7,14 L7,16 L4,16 L4,14 L1,14 Z", "M7.5,1 L10.5,1 L10.5,8 L14,8 L9,13 L4,8 L7.5,8 Z M2,15 L16,15 L16,17 L2,17 Z" });
		readonly TextBox game = new TextBox(), to = new TextBox(); readonly Bones gameSay = new Bones(); readonly TextBlock title = Paint.T("", 28, Paint.Text), toSay = Paint.T("", 13.5, Paint.Dim), level = Paint.T("", 13.5, Paint.Text), small = Paint.T("", 13.5, Paint.Dim), nKnown = Num(), nFilms = Num(), nDrive = Num(), dKnown = Paint.T("", 13, Paint.Dim), dFilms = Paint.T("", 13, Paint.Dim), dDrive = Paint.T("", 13, Paint.Dim), nPart = Num(), nGb = Num(), nLeft = Num(), dPart = Paint.T("", 13, Paint.Dim), dGb = Paint.T("", 13, Paint.Dim), dLeft = Paint.T("", 13, Paint.Dim), spaceHead = Head("Space"), vUsed = Paint.T("", 14.5, Paint.Text, true), vGame = Paint.T("", 14.5, Paint.Text, true), vFree = Paint.T("", 14.5, Paint.Text, true); readonly TextBlock sub = Paint.T("", 14.5, Paint.Dim), chosen = Paint.T("", 13.5, Paint.Dim);
		readonly Finder finder = new Finder(380); readonly Plate next = Plate.Of("Next", 120), back = Plate.Of("Back", 100), pickGame = Plate.Of("Browse...", 104), pickTo = Plate.Of("Browse...", 104), leave = new Plate { Height = 44, Rest = Paint.Inner, Over = Paint.B(0x42434F), Edge = Brushes.Transparent }, qual = new Plate { Height = 36, Width = 128, Rest = Paint.Panel, Over = Paint.Inner }; readonly StackPanel drives = new StackPanel(); readonly Rows what = new Rows(262, 92, 40, "GB"), cards = new Rows(536, 150, 46, "GB"); readonly Ring ring = new Ring(Paint.Blue, Paint.Pink, Paint.Lime); readonly TextBlock nowHead = Paint.T("", 18, Paint.Text, true), nowText = Paint.T("", 13.5, Paint.Dim), nowStep = Paint.T("", 13, Paint.Text), nowPast = Paint.T("", 13, Paint.Dim); readonly Plate down = Plate.Of("Minimise to tray", 168); readonly Perch perch; string part = "", partText = "", under = ""; DateTime partAt; readonly List<string> past = new List<string>(); readonly Under phase = new Under("Unpacking", "Films", "Converting", "Finishing"); readonly Spark s1 = new Spark(0x40B9FF), s2 = new Spark(0x4CC26B), s3 = new Spark(0xFF5F5C);
		readonly Squash desk = new Squash("Desktop", true), menuLink = new Squash("Start menu", true); readonly Hold go = new Hold("Hold to install", 226, 52, 226, true), stop = new Hold("Hold to stop", 226, 40, 226, false); readonly DispatcherTimer late = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(450) }, tick = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(200) }, look = new DispatcherTimer { Interval = TimeSpan.FromMilliseconds(300) };
		Game found; Keys keys; bool gameOk, toOk, ready, failed, told; int asked, sought, quality; Work work; DateTime t0, t1; public bool Checking; string failTitle, failText; static readonly string[] Short = { "Full", "High", "Medium", "Low", "Very low" };

		[DllImport("dwmapi.dll")] static extern int DwmSetWindowAttribute(IntPtr h, int a, ref int v, int n);

		static TextBlock Num() { return Paint.T("-", 25, Paint.Text, true); }
		static TextBlock Head(string s) { Launcher.LoadFonts(); TextBlock t = Paint.T(s, 15.5, Paint.Gold, true); t.FontFamily = Launcher.Serif; return t; }
		static T Gap<T>(T e, double top) where T : FrameworkElement { e.Margin = new Thickness(0, top, 0, 0); return e; }
		static Border Card(FrameworkElement e, double w, double h) { return new Border { Width = w, Height = h, CornerRadius = new CornerRadius(4), Background = Paint.A(0.82, 0x0A1721), BorderBrush = Paint.Line, BorderThickness = new Thickness(1), Padding = new Thickness(21, 18, 21, 17), Child = e, HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Top }; }
		static StackPanel Stack(params UIElement[] l) { StackPanel p = new StackPanel(); foreach (UIElement e in l) p.Children.Add(e); return p; }
		static Border Small(string name, TextBlock n, TextBlock d, Spark s) { Grid g = new Grid(); StackPanel p = Stack(Head(name), Gap(n, 15), Gap(d, 5)); g.Children.Add(p); if (s != null) g.Children.Add(s); d.TextWrapping = TextWrapping.NoWrap; d.TextTrimming = TextTrimming.CharacterEllipsis; return Card(g, 184, 140); }
		static Canvas Lay(params object[] l) { Canvas c = new Canvas(); for (int i = 0; i < l.Length; i += 3) { UIElement e = (UIElement)l[i]; c.Children.Add(e); Canvas.SetLeft(e, Convert.ToDouble(l[i + 1])); Canvas.SetTop(e, Convert.ToDouble(l[i + 2])); } return c; }
		FrameworkElement Edit(TextBox t, string name, Plate p)
		{
			t.Background = Brushes.Transparent; t.Foreground = Paint.Text; t.CaretBrush = Paint.Text; t.BorderThickness = new Thickness(0); t.FontSize = 14; t.VerticalContentAlignment = VerticalAlignment.Center; t.Margin = new Thickness(11, 0, 11, 0); System.Windows.Automation.AutomationProperties.SetName(t, name); p.Rest = Paint.Inner; p.Over = Paint.B(0x42434F); p.Edge = Brushes.Transparent;
			Border b = new Border { CornerRadius = new CornerRadius(8), Background = Paint.Field, BorderBrush = Paint.Line, BorderThickness = new Thickness(1), Child = t, Width = 436, Height = 40, Margin = new Thickness(0, 0, 10, 0) }; t.GotKeyboardFocus += delegate { b.BorderBrush = Paint.Violet; }; t.LostKeyboardFocus += delegate { b.BorderBrush = Paint.Line; }; StackPanel s = new StackPanel { Orientation = Orientation.Horizontal }; s.Children.Add(b); s.Children.Add(p); return s;
		}
		void Page(Canvas c) { c.Visibility = Visibility.Collapsed; c.RenderTransform = new TranslateTransform(); pages.Add(c); stage.Children.Add(c); }
		static FrameworkElement Key_(string d, uint c, string name, TextBlock v) { Path p = new Path { Data = Geometry.Parse(d), Stroke = Paint.B(c), StrokeThickness = 2, Width = 22, Height = 20, Stretch = Stretch.Uniform, HorizontalAlignment = HorizontalAlignment.Left, StrokeLineJoin = PenLineJoin.Round }; return Stack(p, Gap(Paint.T(name, 13, Paint.Dim), 7), Gap(v, 1)); }

		public Face(Book b, string dataFolder)
		{ Clock.Always = true;
			perch = new Perch(this, "Open the installer");
			book = b; data = dataFolder; Title = "Install " + b.Title; Width = 1218; Height = 720; WindowStyle = WindowStyle.None; ResizeMode = ResizeMode.CanMinimize; WindowStartupLocation = WindowStartupLocation.CenterScreen; Background = Paint.Back; FontFamily = new FontFamily("Segoe UI Variable Display, Segoe UI"); UseLayoutRounding = true; TextOptions.SetTextFormattingMode(this, TextFormattingMode.Ideal);
			try { using (System.Drawing.Icon i = System.Drawing.Icon.ExtractAssociatedIcon(System.Windows.Forms.Application.ExecutablePath)) Icon = Imaging.CreateBitmapSourceFromHIcon(i.Handle, Int32Rect.Empty, BitmapSizeOptions.FromEmptyOptions()); } catch (Exception) { }
			SourceInitialized += delegate { try { int d = 1, nob = 1; IntPtr h = new WindowInteropHelper(this).Handle; DwmSetWindowAttribute(h, 20, ref d, 4); DwmSetWindowAttribute(h, 38, ref nob, 4);   } catch (Exception) { } };
			LinearGradientBrush ground = new LinearGradientBrush { StartPoint = new Point(0.15, 0), EndPoint = new Point(0.85, 1) }; ground.GradientStops.Add(new GradientStop(Paint.C(0x0F2A38), 0)); ground.GradientStops.Add(new GradientStop(Paint.C(0x071621), 0.55)); ground.GradientStops.Add(new GradientStop(Paint.C(0x040C13), 1)); ground.Freeze(); root.Background = ground; Content = root; root.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(276) }); root.ColumnDefinitions.Add(new ColumnDefinition()); MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e) { if (!menu.Open && e.GetPosition(root).Y < 66 && !(Keyboard.FocusedElement is TextBox && finder.IsMouseOver)) try { DragMove(); } catch (InvalidOperationException) { } };
			Side(); Grid right = new Grid { Margin = new Thickness(28, 0, 0, 0), Width = 888, HorizontalAlignment = HorizontalAlignment.Left }; Grid.SetColumn(right, 1); root.Children.Add(right);
			right.Children.Add(finder); finder.VerticalAlignment = VerticalAlignment.Top; finder.Margin = new Thickness(0, 10, 0, 0); finder.Opened += delegate { if (work == null && steps.At != 0) steps.Go(0); Seek(); }; title.FontWeight = FontWeights.SemiBold; title.FontFamily = Launcher.Serif; title.Foreground = Paint.Gold; right.Children.Add(Gap(title, 82)); right.Children.Add(Gap(sub, 124)); sub.TextTrimming = TextTrimming.CharacterEllipsis; stage.Margin = new Thickness(0, 162, 0, 0); right.Children.Add(stage);

			  Amounts();
			Page(Lay(Card(Stack(Head("Folder with your game files"), Gap(Edit(game, "Folder with your game files", pickGame), 16), Gap(gameSay, 16)), 594, 218), 0, 0, Small("Game folders", nKnown, dKnown, null), 0, 238, Small("Films", nFilms, dFilms, null), 205, 238, Small("Drive", nDrive, dDrive, null), 410, 238, Card(Stack(Head("What gets installed"), Gap(what, 22)), 274, 378), 614, 0));
			  StackPanel key = new StackPanel { Orientation = Orientation.Horizontal }; FrameworkElement k1 = Key_("M0,2 L18,2 L18,14 L0,14 Z M5,17 L13,17", 0x40B9FF, "Used", vUsed), k2 = Key_("M9,1 L17,5 L17,13 L9,17 L1,13 L1,5 Z M1,5 L9,9 L17,5 M9,9 L9,17", 0xBC36FF, "This game", vGame), k3 = Key_("M4,0 L14,0 L14,18 L4,18 Z M7,3 L11,3", 0x5EFF7E, "Free", vFree); k1.Width = k2.Width = 80; key.Children.Add(k1); key.Children.Add(k2); key.Children.Add(k3); ring.HorizontalAlignment = HorizontalAlignment.Center;
			Page(Lay(Card(Stack(Head("Install to"), Gap(Edit(to, "Install folder", pickTo), 16), Gap(toSay, 14)), 594, 166), 0, 0, Card(Stack(Head("Your drives"), Gap(drives, 12)), 594, 192), 0, 186, Card(Stack(spaceHead, Gap(ring, 26), Gap(key, 28)), 274, 378), 614, 0));
			  Grid q = new Grid { Margin = new Thickness(13, 0, 12, 0) }; level.VerticalAlignment = VerticalAlignment.Center; q.Children.Add(level); q.Children.Add(new Path { Data = Geometry.Parse("M 0,0 L 4.5,4.5 L 9,0"), Stroke = Paint.Text, StrokeThickness = 1.6, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Center }); qual.Face.Child = q; System.Windows.Automation.AutomationProperties.SetName(qual, "Picture quality"); DockPanel qh = new DockPanel { LastChildFill = false }; TextBlock qt = Head("Picture quality to start with"); qt.VerticalAlignment = VerticalAlignment.Center; qh.Children.Add(qt); DockPanel.SetDock(qual, Dock.Right); qh.Children.Add(qual);
			Page(Lay(Card(Stack(qh, Gap(Paint.T("Memory of the graphics card each one is made for:", 13.5, Paint.Dim), 12), Gap(cards, 14), Gap(Paint.T("You can change all of it later in the game, under Settings.", 13.5, Paint.Dim), 12)), 594, 458), 0, 0, Card(Stack(Head("Shortcuts"), Gap(desk, 20), Gap(menuLink, 16)), 274, 156), 614, 0));
			  DockPanel sh = new DockPanel { LastChildFill = false }; TextBlock st = Head("Happening now"); sh.Children.Add(st); phase.Margin = new Thickness(40, 0, 0, -1); sh.Children.Add(phase); sh.Height = 32; nowText.Height = 60; nowText.LineHeight = 20;
			Page(Lay(Small("Progress", nPart, dPart, s1), 0, 0, Small("Step", nGb, dGb, s2), 205, 0, Small("Time left", nLeft, dLeft, s3), 410, 0, Card(Stack(sh, new Border { Height = 1, Background = Paint.Line, Margin = new Thickness(-22, 0, -22, 0) }, Gap(nowHead, 16), Gap(nowText, 6), Gap(nowStep, 8), Gap(nowPast, 14)), 594, 302), 0, 160, Card(Stack(Head("Your choices"), Gap(chosen, 14), Gap(small, 22)), 274, 462), 614, 0));

			StackPanel foot = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Bottom, HorizontalAlignment = HorizontalAlignment.Right, Margin = new Thickness(0, 0, 0, 24) }; back.Margin = new Thickness(0, 0, 10, 0); back.Rest = Paint.Panel; back.Edge = Brushes.Transparent; down.Margin = new Thickness(0, 0, 10, 0); down.Rest = Paint.Panel; down.Edge = Paint.Line; down.Visibility = Visibility.Collapsed; down.ToolTip = "The installer goes on beside the clock"; down.Click += delegate { Lower(); }; foot.Children.Add(down); foot.Children.Add(back); foot.Children.Add(next); right.Children.Add(foot); next.Rest = Paint.VGrad(0x58E2EC, 0x149FB3); next.Over = Paint.VGrad(0x86F0F7, 0x1FB6C8); next.Edge = Paint.Teal; ((TextBlock)next.Face.Child).Foreground = Paint.B(0x06222A); ((TextBlock)next.Face.Child).FontWeight = FontWeights.SemiBold; foreach (Plate pp in new Plate[] { next, back, down, pickGame, pickTo }) pp.Face.CornerRadius = new CornerRadius(4); back.Rest = Paint.A(0.9, 0x0B1A24); back.Edge = Paint.Line;
			Plate x = new Plate { Width = 36, Height = 36, Rest = Brushes.Transparent, Over = Paint.Inner, Edge = Brushes.Transparent }, mi = new Plate { Width = 36, Height = 36, Rest = Brushes.Transparent, Over = Paint.Inner, Edge = Brushes.Transparent }; x.Face.Child = Sign("M 0,0 L 10,10 M 10,0 L 0,10"); mi.Face.Child = Sign("M 0,0 L 11,0"); System.Windows.Automation.AutomationProperties.SetName(x, "Close"); System.Windows.Automation.AutomationProperties.SetName(mi, "Minimise"); StackPanel top = new StackPanel { Orientation = Orientation.Horizontal, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Top, Margin = new Thickness(0, 14, 0, 0) }; top.Children.Add(mi); top.Children.Add(x); right.Children.Add(top); x.Click += delegate { Close(); }; mi.ToolTip = "Minimise"; mi.Click += delegate { Lower(); }; Grid.SetColumnSpan(menu, 2); root.Children.Add(menu);

			Machine.Look(); List<string> cn = new List<string> { "Full", "High", "Medium", "Low", "Very low" }; List<double> cv = new List<double> { 12, 8, 6, 4, 2 }; List<Brush> cb = new List<Brush> { Paint.Blue, Paint.Pink, Paint.Lime, Paint.Teal, Paint.Gold }; if (Machine.CardGb > 0) { cn.Add(Machine.Card.Replace("NVIDIA GeForce ", "").Replace("AMD Radeon ", "Radeon ") + " (yours)"); cv.Add(Math.Round(Machine.CardGb)); cb.Add(Paint.Coral); } cards.Set(cn.ToArray(), cv.ToArray(), cb.ToArray()); Level(Machine.CardGb > 0 ? Quality.For(Machine.CardGb) : 0);
			steps.Chosen += Turn; next.Click += delegate { steps.Go(steps.At + 1); }; back.Click += delegate { steps.Go(steps.At - 1); }; qual.Click += delegate { menu.Show(qual, Short, new string[] { "As on the first computer", "Lighter shadows and textures", "For cards with 6 GB", "Drawn smaller, no ray tracing", "For the weakest computers" }, quality, Level, true); };
			pickGame.Click += delegate { string s = Pick.Folder(new Owner(this), "The folder with your game files", game.Text); if (s != null) game.Text = s; }; pickTo.Click += delegate { string s = Pick.Folder(new Owner(this), "Where to install the game", to.Text); if (s != null) to.Text = Proper(s); }; leave.Click += delegate { Close(); };
			late.Tick += delegate { late.Stop(); CheckGame(); }; look.Tick += delegate { look.Stop(); Seek(); }; finder.Box.TextChanged += delegate { look.Stop(); if (finder.Open) look.Start(); }; finder.Box.PreviewKeyDown += delegate(object s, KeyEventArgs e) { if (e.Key == Key.Down && menu.Open) { menu.MoveFocus(new TraversalRequest(FocusNavigationDirection.First)); e.Handled = true; } };
			game.TextChanged += delegate { gameOk = false; keys = null; Blank(); if (game.Text.Trim() == "") Plain_(); else gameSay.Wait(); Enable(); late.Stop(); late.Start(); }; to.TextChanged += delegate { CheckTo(); }; go.Done += Go; stop.Done += delegate { if (work != null) { work.Stop = true; stop.IsEnabled = false; } }; tick.Tick += delegate { Tick(); }; Blank(); Plain_(); to.Text = Place(); Enable(); Turn(0);
			Closing += delegate(object s, System.ComponentModel.CancelEventArgs e) { if (work == null || ready) return; e.Cancel = true; if (!work.Stop && MessageBox.Show(this, "Stop the installation?", Title, MessageBoxButton.YesNo, MessageBoxImage.Question) == MessageBoxResult.Yes) work.Stop = true; }; Loaded += delegate { Clock.Start(); }; StateChanged += delegate { if (WindowState == WindowState.Minimized && Runs) Later(Lower); }; Closed += delegate { perch.Drop(); }; Dispatcher.UnhandledException += delegate(object s, DispatcherUnhandledExceptionEventArgs e) { if (Runs) e.Handled = true; };
		}
		bool Runs { get { return work != null && !ready; } }
		void Lower() { if (!Runs) { WindowState = WindowState.Minimized; return; } perch.Lower(); Fill(); }
		void Fill() { perch.Give(work != null && work.Stop ? "Stopping" : "Installing the game", go.Part, part == "" ? "Getting ready" : part, partText, under); }
		static Path Sign(string d) { return new Path { Data = Geometry.Parse(d), Stroke = Paint.Dim, StrokeThickness = 1.4, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center }; }

		void Amounts()
		{
			double g = 1073741824.0; if (book.Items.Count == 0) { what.Set(new string[] { "Game", "Films" }, new double[] { (Work.Need(book) - book.FilmBytes) / g, book.FilmBytes / g }, new Brush[] { Paint.Blue, Paint.Lime }); return; }
			long[] k = Kinds(); what.Set(new string[] { "Game", "Sound, data", "Films", "Unreal" }, new double[] { k[0] / g, k[1] / g, k[2] / g, k[3] / g }, new Brush[] { Paint.Blue, Paint.Pink, Paint.Lime, Paint.Coral });
		}
		long[] Kinds() { long[] k = new long[4]; foreach (Item i in book.Items) { string p = i.Path.Replace('\\', '/'); if (p.EndsWith(".ucas") || p.EndsWith(".utoc") || p.EndsWith(".pak")) k[0] += i.Size; else if (p.StartsWith("NexusUE/Content/", StringComparison.OrdinalIgnoreCase)) k[1] += i.Size; else k[3] += i.Size; } k[2] = book.FilmBytes; return k; }

		void Side()
		{
			Border bar = new Border { Height = 64, VerticalAlignment = VerticalAlignment.Top, Background = Paint.VGrad(0x0E2029, 0x091520), Effect = Paint.Shadow(14, 3, 0.5) }; Grid.SetColumnSpan(bar, 2); LinearGradientBrush gold = new LinearGradientBrush { StartPoint = new Point(0, 0), EndPoint = new Point(1, 0) }; gold.GradientStops.Add(new GradientStop(Paint.C(0x3A2E14), 0)); gold.GradientStops.Add(new GradientStop(Paint.C(0xC8AA6E), 0.5)); gold.GradientStops.Add(new GradientStop(Paint.C(0x3A2E14), 1)); gold.Freeze(); Border rule = new Border { Height = 2, VerticalAlignment = VerticalAlignment.Top, Margin = new Thickness(0, 64, 0, 0), Background = gold }; Grid.SetColumnSpan(rule, 2);
			Border side = new Border { Background = Paint.A(0.45, 0x050F17), BorderBrush = Paint.Line, BorderThickness = new Thickness(0, 0, 1, 0), Margin = new Thickness(0, 66, 0, 0) }; Grid g = new Grid(); side.Child = g; root.Children.Add(side); root.Children.Add(bar); root.Children.Add(rule); StackPanel l = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(24, 0, 0, 0) }; l.Children.Add(Launcher.Logo()); TextBlock n = Paint.T("INSTALLER", 15, Paint.Dim, true); n.FontFamily = Launcher.Serif; n.VerticalAlignment = VerticalAlignment.Center; n.Margin = new Thickness(18, 2, 0, 0); l.Children.Add(n); bar.Child = l;
			TextBlock sh = Head("Set-up"); sh.VerticalAlignment = VerticalAlignment.Top; sh.Margin = new Thickness(24, 20, 0, 0); g.Children.Add(sh); steps.Margin = new Thickness(18, 52, 0, 0); steps.VerticalAlignment = VerticalAlignment.Top; g.Children.Add(steps); go.VerticalAlignment = VerticalAlignment.Bottom; go.Margin = new Thickness(0, 0, 0, 122); go.HorizontalAlignment = HorizontalAlignment.Center; g.Children.Add(go);
#if CLEAN

			Plate gift = new Plate { Height = 36, Width = 226, Rest = Paint.A(0.9, 0x0B1A24), Over = Paint.Inner, Edge = Paint.Line, VerticalAlignment = VerticalAlignment.Bottom, HorizontalAlignment = HorizontalAlignment.Center, Margin = new Thickness(0, 0, 0, 74) }; TextBlock gt = Paint.T("Support this project", 13.5, Paint.Text); gt.HorizontalAlignment = HorizontalAlignment.Center; gt.VerticalAlignment = VerticalAlignment.Center; gift.Face.Child = gt; gift.ToolTip = "Opens PayPal in your browser"; System.Windows.Automation.AutomationProperties.SetName(gift, "Support this project, opens PayPal in your browser");
			gift.Click += delegate { try { Process.Start(new ProcessStartInfo("https://www.paypal.com/donate/?hosted_button_id=2JPR9RPJXEZD8") { UseShellExecute = true }); } catch (Exception) { } }; g.Children.Add(gift);
#endif
			StackPanel h = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(16, 0, 0, 0) }; h.Children.Add(new Path { Data = Geometry.Parse("M 9,1 L 2,1 L 2,15 L 9,15 M 6,8 L 15,8 M 11.5,4.5 L 15,8 L 11.5,11.5"), Stroke = Paint.VioletUp, StrokeThickness = 2, VerticalAlignment = VerticalAlignment.Center }); TextBlock c = Paint.T("Close", 14.5, Paint.Text); c.Margin = new Thickness(14, 0, 0, 1); c.VerticalAlignment = VerticalAlignment.Center; h.Children.Add(c); leave.Face.Child = h; System.Windows.Automation.AutomationProperties.SetName(leave, "Close"); leave.Width = 226; leave.Height = 40; leave.Rest = Paint.A(0.9, 0x0B1A24); leave.Edge = Paint.Line; leave.VerticalAlignment = stop.VerticalAlignment = VerticalAlignment.Bottom; leave.HorizontalAlignment = stop.HorizontalAlignment = HorizontalAlignment.Center; leave.Margin = stop.Margin = new Thickness(0, 0, 0, 24); stop.Visibility = Visibility.Collapsed; stop.Magnet = false; stop.Seconds = 0.8; g.Children.Add(leave); g.Children.Add(stop);
		}

		void Say(string t, string a, string green, string b, Brush c = null) { title.Text = t; sub.Inlines.Clear(); sub.Inlines.Add(a); if (green != "") sub.Inlines.Add(new System.Windows.Documents.Run(green) { Foreground = c ?? Paint.Good }); sub.Inlines.Add(b); }
		void Words()
		{
			if (work != null && !ready) return; string need = Work.Gb(Work.Need(book));
			if (steps.At == 0) { if (gameOk && whole) Say("Your game files", "This is the game. Everything it needs ", "is there", "."); else if (gameOk) Say("Your game files", "This is the game, but something is missing in the folder.", "", ""); else Say("Your game files", "Choose the folder with \"characters\", \"levels\" and \"movies\" in it. Nothing in it is changed.", "", ""); }
			else if (steps.At == 1) Say("Install folder", "The game needs ", need, ". Program Files is the usual place, but any folder will do.");
			else if (steps.At == 2) Say("Options", "Your graphics card fits ", Short[Machine.CardGb > 0 ? Quality.For(Machine.CardGb) : 0], " best.");
			else if (ready) Say("Installed", "The game is ", "ready to play", ".");
			else if (failed) Say(failTitle, failText, "", "");
			else if (gameOk && toOk) Say("Ready to install", "Hold the button on the left until it is full. It takes ", "a few minutes", "."); else Say("Almost there", gameOk ? "The install folder is not right yet." : "Your game files are still missing: go to the first step.", "", "");
		}
		void Turn(int n)
		{
			menu.Close(); for (int i = 0; i < pages.Count; ++i) { FrameworkElement p = pages[i]; if (i != n) { p.Visibility = Visibility.Collapsed; continue; } if (p.Visibility == Visibility.Visible) continue; p.Visibility = Visibility.Visible; if (Clock.Moves) { p.BeginAnimation(OpacityProperty, new DoubleAnimation(0, 1, TimeSpan.FromMilliseconds(200))); ((TranslateTransform)p.RenderTransform).BeginAnimation(TranslateTransform.YProperty, new DoubleAnimation(8, 0, TimeSpan.FromMilliseconds(280)) { EasingFunction = new CubicEase { EasingMode = EasingMode.EaseOut } }); } }
			bool idle = work == null; back.Visibility = n > 0 && idle ? Visibility.Visible : Visibility.Collapsed; next.Visibility = n < 3 && idle ? Visibility.Visible : Visibility.Collapsed; if (n == 1) Drives(); if (n == 3 && idle) Zero(); Enable();
		}
		void Zero() { nPart.Text = "0%"; dPart.Text = "Not started"; nGb.Text = "-"; dGb.Text = ""; part = partText = under = ""; past.Clear(); nowHead.Text = "Not started"; nowText.Text = "While it installs, this place tells you what is being made."; nowStep.Text = nowPast.Text = ""; nLeft.Text = "-"; dLeft.Text = ""; s1.Clear(); s2.Clear(); s3.Clear(); phase.Go(0); }
		void Choices() { string l = desk.IsChecked == true ? menuLink.IsChecked == true ? "Desktop and Start menu" : "Desktop" : menuLink.IsChecked == true ? "Start menu" : "None"; chosen.Inlines.Clear(); string[] a = { "Folder", to.Text.Trim(), "Picture quality", Short[quality], "Shortcuts", l }; for (int i = 0; i < a.Length; i += 2) { chosen.Inlines.Add(new System.Windows.Documents.Run(a[i] + "\n")); chosen.Inlines.Add(new System.Windows.Documents.Run(a[i + 1] + (i < 4 ? "\n\n" : "")) { Foreground = Paint.Text }); } }
		void Enable() { bool idle = work == null; for (int i = 0; i < 3; ++i) steps.Allow(i, idle); finder.IsEnabled = idle; finder.Opacity = idle ? 1 : 0.45; go.IsEnabled = !idle || gameOk && toOk; next.IsEnabled = steps.At == 0 ? gameOk : steps.At == 1 ? toOk : true; Choices(); Words(); }
		bool whole = true;
		void Level(int n) { quality = n; level.Text = Short[n]; Choices(); }
		static void Tell(TextBlock l, string s, Brush b) { l.Text = s; l.Foreground = b; }
		void Plain_() { gameSay.Give(Paint.T("Browse to the folder, or press the lens above to search your drives for it.", 13.5, Paint.Dim)); }
		void Blank() { nKnown.Text = nFilms.Text = nDrive.Text = "-"; dKnown.Text = "of " + Game.Parts.Length; dFilms.Text = book.Films.Count > 0 ? "of " + book.Films.Count : ""; dDrive.Text = ""; dKnown.Foreground = dFilms.Foreground = Paint.Dim; }
		public void Folders(string g, string t) { if (t != null) to.Text = t; if (g != null) game.Text = g; }
		static string Place() { return IOPath.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), Work.Name); }
		static string Proper(string s) { try { return Work.Installed(s) || (Directory.Exists(s) && Directory.GetFileSystemEntries(s).Length == 0) || s.TrimEnd('\\').EndsWith(Work.Name, StringComparison.OrdinalIgnoreCase) ? s : IOPath.Combine(s, Work.Name); } catch (Exception) { return IOPath.Combine(s, Work.Name); } }
		void Later(Action a) { Dispatcher.BeginInvoke(a); }

		void Drives()
		{
			drives.Children.Clear(); int n = 0; Brush[] c = { Paint.Blue, Paint.Pink, Paint.Lime, Paint.Coral }; string now = to.Text.Trim(); string sys = (IOPath.GetPathRoot(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles)) ?? "C:\\");
			try
			{
				foreach (DriveInfo d in DriveInfo.GetDrives())
				{
					if (d.DriveType != DriveType.Fixed || !d.IsReady || n == 3) continue; string name = d.Name; double part = 1 - (double)d.AvailableFreeSpace / d.TotalSize; bool on = now.StartsWith(name, StringComparison.OrdinalIgnoreCase), room = d.AvailableFreeSpace > Work.Need(book) + (2L << 30); Plate p = new Plate { Height = 38, Rest = on ? Paint.Inner : Paint.Panel, Over = Paint.Inner, Edge = Brushes.Transparent, Margin = new Thickness(-10, 1, -10, 1), Width = 570 }; Canvas k = new Canvas(); TextBlock a = Paint.T(name.TrimEnd('\\'), 14, Paint.Text, true); k.Children.Add(a); Canvas.SetLeft(a, 10); Canvas.SetTop(a, 9); Border t = new Border { Width = 330, Height = 12, CornerRadius = new CornerRadius(6), Background = Paint.B(0x454652) }, u = new Border { Width = Math.Max(12, 330 * part), Height = 12, CornerRadius = new CornerRadius(6), Background = c[n] }; k.Children.Add(t); k.Children.Add(u); Canvas.SetLeft(t, 58); Canvas.SetTop(t, 13); Canvas.SetLeft(u, 58); Canvas.SetTop(u, 13); TextBlock f = Paint.T(Work.Gb(d.AvailableFreeSpace) + " free" + (room ? "" : ", too little"), 13.5, room ? Paint.Text : Paint.Bad); k.Children.Add(f); Canvas.SetLeft(f, 406); Canvas.SetTop(f, 9);
					p.Face.Child = k; System.Windows.Automation.AutomationProperties.SetName(p, "Install on drive " + name.TrimEnd('\\')); p.Click += delegate { to.Text = string.Equals(name, sys, StringComparison.OrdinalIgnoreCase) ? Place() : name + "Games\\" + Work.Name; }; drives.Children.Add(p); ++n;
				}
			}
			catch (Exception) { }
		}

		static void Names(string at, string word, int deep, List<string> o, Func<bool> on)
		{
			string[] l; try { l = Directory.GetDirectories(at); } catch (Exception) { return; } if (!on() || o.Count >= 60) return;
			foreach (string d in l) { string n = IOPath.GetFileName(d); if (n.StartsWith("$") || n.StartsWith(".") || n.Equals("Windows", StringComparison.OrdinalIgnoreCase) || n.StartsWith("ProgramData", StringComparison.OrdinalIgnoreCase) || n.Equals("AppData", StringComparison.OrdinalIgnoreCase) || n.Equals("System Volume Information", StringComparison.OrdinalIgnoreCase)) continue; string z = n.ToLowerInvariant().Replace("'", "").Replace(" ", ""); if (word == "" ? z.Contains("demon") && z.Contains("soul") : z.Contains(word)) o.Add(d); }
			if (deep > 1) foreach (string d in l) { string n = IOPath.GetFileName(d); if (!on()) return; if (n.StartsWith("$") || n.Equals("Windows", StringComparison.OrdinalIgnoreCase) || n.StartsWith("ProgramData", StringComparison.OrdinalIgnoreCase)) continue; Names(d, word, deep - 1, o, on); }
		}
		static List<string> Hunt(string word, Func<bool> on)
		{
			word = word.Trim().ToLowerInvariant().Replace("'", "").Replace(" ", ""); List<string> l = new List<string>(), good = new List<string>(); try { foreach (DriveInfo d in DriveInfo.GetDrives()) if (d.DriveType != DriveType.CDRom && d.DriveType != DriveType.Network && d.IsReady) Names(d.Name, word, 3, l, on); } catch (Exception) { }
			foreach (string s in l) { if (!on()) return good; Game g = Game.Find(s); if (g != null && !good.Contains(g.Root)) good.Add(g.Root); if (good.Count == 6) break; } return good;
		}
		void Seek()
		{
			if (!finder.Open) return; int me = ++sought; string w = finder.Box.Text; ThreadPool.QueueUserWorkItem(delegate
			{
				List<string> l = Hunt(w, () => me == sought); Later(() => { if (me != sought || !finder.Open) return; List<string> n = new List<string>(), m = new List<string>(); foreach (string s in l) { n.Add(IOPath.GetFileName(s.TrimEnd('\\')).Length > 0 ? IOPath.GetFileName(s.TrimEnd('\\')) : s); m.Add(s); } if (l.Count == 0) { n.Add("No game folder found"); m.Add(w == "" ? "Type a part of its name, or use Browse" : "Try another part of its name, or use Browse"); } menu.Show(finder, n, m, -1, i => { if (i < l.Count) { finder.Set(false); game.Text = l[i]; } }, false); });
			});
		}

		public void Search() { ThreadPool.QueueUserWorkItem(delegate { List<string> l = Hunt("", () => true); if (l.Count > 0) Later(() => { if (game.Text == "") game.Text = l[0]; }); }); }

		void CheckGame()
		{
			string f = game.Text; int me = ++asked; if (f.Trim() == "") return; Checking = true; gameSay.Wait();
			ThreadPool.QueueUserWorkItem(delegate
			{
				string s; Keys k = null; Game g = null; DateTime at = DateTime.Now; int good = 0, films = 0;
				try { s = Ask.Judge(f, book, out g, out k, (i, n) => me == asked); if (g != null) { good = Ask.Good; foreach (Film m in book.Films) if (File.Exists(g.At(m.Kind, m.Path))) ++films; } } catch (OperationCanceledException) { return; } catch (Exception e) { s = e.Message; k = null; }
				bool owns = g != null && k != null;
				int rest = Clock.Moves ? 450 - (int)(DateTime.Now - at).TotalMilliseconds : 0; if (rest > 0) Thread.Sleep(rest);
				Later(() =>
				{
					if (me != asked) return; found = g; keys = owns ? k : null; gameOk = owns; whole = s == ""; if (gameOk) gameSay.Give(Paint.T("Right folder", 15, Paint.Good, true), Paint.T(s != "" ? s : g.Root, 13.5, s != "" ? Paint.Text : Paint.Dim)); else gameSay.Give(Paint.T("Not the right folder", 15, Paint.Bad, true), Paint.T(s, 13.5, Paint.Text));
					if (g != null) { nKnown.Text = good.ToString(); Tell(dKnown, "of " + Game.Parts.Length + (good == Game.Parts.Length ? ", all there" : ", some missing"), good == Game.Parts.Length ? Paint.Good : Paint.Bad); nFilms.Text = films.ToString(); Tell(dFilms, "of " + book.Films.Count + (films == book.Films.Count ? ", all there" : ", some missing"), films == book.Films.Count ? Paint.Good : Paint.Bad); string dr = IOPath.GetPathRoot(g.Root); nDrive.Text = dr.TrimEnd('\\'); try { dDrive.Text = new DriveInfo(dr).VolumeLabel; } catch (Exception) { } }
					if (gameOk && !told) { told = true; Amounts(); } CheckTo(); Enable(); Checking = false;
				});
			});
		}
		void CheckTo()
		{
			toOk = false; string t = to.Text.Trim(), full; long need = Work.Need(book);
			try { full = IOPath.GetFullPath(t); if (t.Length < 3 || t[1] != ':') throw new Exception(); } catch (Exception) { Tell(toSay, "Write a folder with its drive, for example C:\\Games\\" + Work.Name + ".", Paint.Bad); Enable(); return; }
			long free = Work.Free(full); string drive = IOPath.GetPathRoot(full).TrimEnd('\\'); bool old = Work.Installed(full), any = false; try { any = !old && Directory.Exists(full) && Directory.GetFileSystemEntries(full).Length > 0; } catch (Exception) { }
			try { DriveInfo d = new DriveInfo(drive); long used = d.TotalSize - d.TotalFreeSpace, left = Math.Max(0, free - (old ? 0 : need)); ring.Set(used, need, left); spaceHead.Text = "Space on " + drive; vUsed.Text = Work.Gb(used); vGame.Text = Work.Gb(need); vFree.Text = Work.Gb(left); } catch (Exception) { }
			if (free < 0) Tell(toSay, "There is no drive " + drive + ".", Paint.Bad); else if (full.Length > Work.LongestFolder) Tell(toSay, "The name of this folder is too long for Windows. Choose a shorter one.", Paint.Bad); else if (full.TrimEnd('\\').Length <= 2) Tell(toSay, "Choose a folder, not the whole drive, for example " + IOPath.Combine(full, Work.Name) + ".", Paint.Bad);
			else if (found != null && (full.TrimEnd('\\') + "\\").StartsWith(found.Root.TrimEnd('\\') + "\\", StringComparison.OrdinalIgnoreCase)) Tell(toSay, "Not inside your game files. Choose another folder.", Paint.Bad); else if (any) Tell(toSay, "This folder is not empty. Choose a new one, for example " + IOPath.Combine(full, Work.Name) + ".", Paint.Bad);
			else if (!old && free < need + (2L << 30)) Tell(toSay, "Only " + Work.Gb(free) + " are free on " + drive + ". Choose another drive.", Paint.Bad);
			else { toOk = true; Tell(toSay, old ? "An older copy is here: it is replaced. Your saves and settings stay." : full.StartsWith(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), StringComparison.OrdinalIgnoreCase) ? "Good. Windows will ask for your permission once." : "Good.", Paint.Dim); }
			if (steps.At == 1) Drives(); Enable();
		}

		string authToken = "", authId = "", authName = ""; public bool SkipAuth;
		void Go()
		{
			if (ready) { try { Process.Start(new ProcessStartInfo(work.Exe) { WorkingDirectory = work.To, UseShellExecute = true }); Close(); } catch (Exception e) { MessageBox.Show(this, e.Message, Title); } return; }
			if (work != null || !gameOk || !toOk) return;
			if (!SkipAuth && string.IsNullOrEmpty(authToken)) { go.Rest("Hold to install", true); RequireSignIn(); return; }
			System.Drawing.Rectangle r = System.Windows.Forms.Screen.PrimaryScreen.Bounds; work = new Work { Data = data, Book = book, Keys = keys, Game = found, To = to.Text.Trim(), Quality = quality, Shortcut = desk.IsChecked == true, StartMenu = menuLink.IsChecked == true, Width = r.Width, Height = r.Height }; Busy(); Work w = work;
			Thread t = new Thread(delegate() { Exception bad = null; try { Rights.Ensure(w.To); w.Run(); } catch (Exception e) { bad = e; } Later(() => End(bad)); }); t.IsBackground = true; t.Priority = ThreadPriority.BelowNormal; t.SetApartmentState(ApartmentState.STA); t.Start();
		}
		void RequireSignIn()
		{
			DsDialog d = new DsDialog(this, "Sign in to install", 780, 420); Gate g = new Gate(d.Body, "", "") { Got = delegate (Dictionary<string, object> o) { authToken = AuthClient.Get(o, "token"); authId = AuthClient.Get(o, "id"); authName = AuthClient.Get(o, "name"); }, End = delegate { try { d.Close(); } catch (Exception) { } Go(); } }; g.In(); d.ShowDialog();
		}
		void Busy() { failed = false; finder.Set(false); go.Work(); go.Words = "Getting ready"; heart.Part = 0; heart.Full = false; stop.IsEnabled = true; stop.Rest("Hold to stop", true); stop.Visibility = Visibility.Visible; leave.Visibility = Visibility.Collapsed; steps.Go(3); Zero(); Say("Getting ready", "Say Yes if Windows asks for permission.", "", ""); small.Text = ""; nowHead.Text = "Getting ready"; nowText.Text = "The folder is prepared. Say Yes if Windows asks for permission."; down.Visibility = Visibility.Visible; Calm.Begin(); TaskbarItemInfo = new System.Windows.Shell.TaskbarItemInfo { ProgressState = System.Windows.Shell.TaskbarItemProgressState.Normal }; Enable(); t0 = DateTime.MinValue; tick.Start(); }
		void Tick()
		{
			if (work == null || work.Say == "") return; DateTime now = DateTime.Now; if (t0 == DateTime.MinValue) t0 = t1 = now; string say = work.Say; double p = work.Total > 0 ? Math.Min(1, (double)work.Done / work.Total) : 0; go.Part = p; heart.Part = p; go.Words = (int)(p * 100) + "%"; if (TaskbarItemInfo != null) TaskbarItemInfo.ProgressValue = p;
			bool films = say.StartsWith("Copying"), first = say.StartsWith("Unpacking"), conv = say.StartsWith("Converting"); phase.Go(first ? 0 : films ? 1 : conv ? 2 : 3); nPart.Text = (int)(p * 100) + "%"; dPart.Text = first ? "Unpacking" : films ? "Films" : conv ? "Converting" : "Finishing";
			string[] d = Tale.Of(say); if (part == "" || part != d[0] && (now - partAt).TotalSeconds > 5) { part = d[0]; partText = d[1]; partAt = now; }
			string e; while (work.Ended.TryDequeue(out e)) { e = Tale.Of("Converting: " + e)[0]; past.Remove(e); past.Add(e); if (past.Count > 3) past.RemoveAt(0); }
			TimeSpan s = now - t0; double share = conv ? (work.Done - work.ConvFrom) / (double)Work.Weight : 0, left = share > 0.02 ? (now - work.ConvAt).TotalSeconds * (1 - share) / share : -1; string run = "Running for " + (s.TotalHours >= 1 ? (int)s.TotalHours + ":" + s.Minutes.ToString("00") : s.Minutes.ToString()) + ":" + s.Seconds.ToString("00");
			if (conv && work.StepAll > 0) { nGb.Text = work.StepNo.ToString(); dGb.Text = "of " + work.StepAll; } if (left >= 0) { nLeft.Text = Tale.Span(left); dLeft.Text = "about"; } else if (conv || first) { nLeft.Text = "-"; dLeft.Text = "known in a moment"; } else { nLeft.Text = "1 min"; dLeft.Text = "or less"; }
			nowHead.Text = part; nowText.Text = partText; nowStep.Text = run + (conv && work.StepAll > 0 ? ".  Step " + work.StepNo + " of " + work.StepAll + "." : "."); nowPast.Text = past.Count == 0 ? "" : "\u2713  " + string.Join("\n\u2713  ", past.ToArray()); under = (left >= 0 ? "About " + Tale.Span(left) + " left. " : "") + run + ".";
			if (work.Stop) Say("Stopping", "What was written is taken back.", "", ""); else Say("Installing", "You can minimise this and do something else. It goes on beside the clock.", "", "");
			if (Calm.Battery) Tell(small, "Running on battery: Windows holds the processor back. Plug in the charger and this goes a lot faster.", Paint.Gold); else Tell(small, "How long it takes depends on the processor and the drive. The computer stays awake until it is done.", Paint.Dim);
			Fill(); if ((now - t1).TotalSeconds >= 1) { t1 = now; s1.Add(p); s2.Add(work.StepNo); if (left >= 0) s3.Add(left); }
		}
		void End(Exception bad)
		{
			tick.Stop(); stop.Visibility = Visibility.Collapsed; leave.Visibility = Visibility.Visible; down.Visibility = Visibility.Collapsed; Calm.End(); if (TaskbarItemInfo != null) TaskbarItemInfo.ProgressState = System.Windows.Shell.TaskbarItemProgressState.None; small.Foreground = Paint.Dim; bool low = perch.In;
			if (bad == null) { ready = true; if (!string.IsNullOrEmpty(authToken)) { try { Account ac = Account.Load(work.To); ac.Token = authToken; if (authId != "") ac.Id = authId; if (authName != "") ac.Name = authName; ac.Save(work.To); } catch (Exception) { } } go.Part = 1; heart.Part = 1; heart.Full = true; go.Rest("Start the game", false); nPart.Text = "100%"; dPart.Text = "Done"; dPart.Foreground = Paint.Good; nGb.Text = work.StepAll > 0 ? work.StepAll.ToString() : "-"; dGb.Text = "all done"; nLeft.Text = "0 min"; dLeft.Text = ""; phase.Go(3); nowHead.Text = "Everything is ready"; nowText.Text = "The game files were made out of your own copy and are in their places."; nowStep.Text = nowPast.Text = ""; int n = work.FilmNotes.Count; Enable(); small.Text = work.RuntimeNote.StartsWith("!") ? work.RuntimeNote.Substring(1) : n > 0 ? n + (n == 1 ? " film is" : " films are") + " missing or different in your game files. The game runs without." : "The first start prepares the graphics on a page of its own. That takes some minutes, once."; go.IsEnabled = true; if (low) { perch.Give("Installed", 1, "The game is ready", "", "Click here to open the installer."); perch.Pin(); } else go.Focus(); return; }
			bool half = work.Half, quiet = bad is OperationCanceledException && !half; string s = bad is OperationCanceledException ? half ? "It was stopped in the middle." : "Nothing was left behind." : bad is Plain || bad is InvalidDataException ? bad.Message : bad is CryptographicException ? "The package is damaged. Copy the whole folder again." : bad.GetType().Name + ": " + bad.Message; if (half) s += " The older copy in this folder is now half replaced and may not start: install once more and let it finish. Your saves and settings are still there.";
			if (low) perch.Raise(); work = null; failed = true; failTitle = quiet ? "Stopped" : "Not installed"; failText = quiet ? s : "See the note at the right."; heart.Part = 0; go.Rest("Hold to install", true); Turn(3); Tell(small, quiet ? "" : s, Paint.Bad);
		}

		public double StopAt; public void Shots(string dir, string g, string t, bool really)
		{ SkipAuth = true;
			Directory.CreateDirectory(dir); WindowStartupLocation = WindowStartupLocation.Manual; Left = -20000; Top = -20000; ShowInTaskbar = false; ShowActivated = false; Show(); Action<double> idle = s => { DateTime e = DateTime.Now.AddSeconds(s); while (DateTime.Now < e) { DispatcherFrame f = new DispatcherFrame(); Dispatcher.BeginInvoke(DispatcherPriority.Background, (Action)(() => f.Continue = false)); Dispatcher.PushFrame(f); Thread.Sleep(5); } };
			Action<string> shot = n => { UpdateLayout(); RenderTargetBitmap b = new RenderTargetBitmap((int)(root.ActualWidth * 1.5), (int)(root.ActualHeight * 1.5), 144, 144, PixelFormats.Pbgra32); b.Render(root); PngBitmapEncoder p = new PngBitmapEncoder(); p.Frames.Add(BitmapFrame.Create(b)); using (FileStream f = File.Create(IOPath.Combine(dir, n + ".png"))) p.Save(f); }; Action wait = delegate { DateTime e = DateTime.Now.AddSeconds(60); do idle(0.05); while ((Checking || late.IsEnabled) && DateTime.Now < e); idle(0.8); }; Action<RoutedEvent> hand = ev => go.RaiseEvent(new MouseButtonEventArgs(Mouse.PrimaryDevice, Environment.TickCount, MouseButton.Left) { RoutedEvent = ev });
			idle(0.9); shot("01 start"); finder.Set(true); idle(6); shot("02 search"); menu.Close(); finder.Set(false); idle(0.5); game.Text = Environment.GetFolderPath(Environment.SpecialFolder.Windows) + "\\Fonts"; idle(0.35); shot("03 skeleton"); wait(); shot("04 wrong folder"); if (g != null) { game.Text = g; wait(); } shot("05 right folder"); steps.Go(1); idle(0.1); shot("06 step glides"); idle(1); if (t != null) to.Text = t; idle(0.6); shot("07 folder"); steps.Go(2); idle(1); shot("08 options"); menu.Show(qual, Short, new string[] { "As on the first computer", "Lighter shadows and textures", "For cards with 6 GB", "Drawn smaller, no ray tracing", "For the weakest computers" }, quality, Level, false); idle(0.5); shot("09 menu"); menu.Close(); idle(0.3); steps.Go(3); idle(0.8);
			hand(PreviewMouseLeftButtonDownEvent); idle(0.5); shot("10 half held"); hand(PreviewMouseLeftButtonUpEvent); idle(0.8); File.WriteAllText(IOPath.Combine(dir, "hold.txt"), "let go early: " + (work == null ? "nothing started" : "STARTED") + "\r\n");
			if (really) { desk.IsChecked = menuLink.IsChecked = false; hand(PreviewMouseLeftButtonDownEvent); for (int i = 0; i < 200 && work == null; ++i) idle(0.02); hand(PreviewMouseLeftButtonUpEvent); File.AppendAllText(IOPath.Combine(dir, "hold.txt"), "held to the end: " + (work != null ? "started" : "NOT STARTED") + "\r\n"); bool a = false, m = false; while (work != null && !ready) { idle(0.05); if (StopAt > 0 && work != null && go.Part > StopAt) work.Stop = true; if (!a && go.Part > 0.45) { a = true; shot("11 at work"); } if (!m && work != null && work.Say.StartsWith("Copying")) { idle(1.2); m = true; shot("12 films"); } } idle(2); shot(ready ? "13 done" : "13 not installed"); return; }
			work = new Work { To = to.Text, Total = 30L << 30, Say = "Unpacking the game" }; Busy(); tick.Stop(); Random r = new Random(4); t0 = DateTime.Now.AddSeconds(-12); for (int i = 0; i < 11; ++i) { work.Done += (long)(1.1e9 * (0.6 + 0.5 * r.NextDouble())); t1 = DateTime.Now.AddSeconds(-1); Tick(); } idle(1.4); shot("11 at work"); End(null); idle(2.2); shot("13 done");
		}
	}
}
