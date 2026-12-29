using System;
using System.Collections.Generic;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Controls.Primitives;
using System.Windows.Input;
using System.Windows.Markup;
using System.Windows.Media;
using System.Windows.Media.Animation;
using System.Windows.Shapes;

namespace DsPack
{

	class Spring
	{
		public double X, V, To, K, D; public Spring(double k, double d) { K = k; D = d; }
		public void Step(double dt) { if (!Clock.Moves) { X = To; V = 0; return; } int n = Math.Max(1, (int)Math.Ceiling(dt / 0.004)); dt /= n; for (int i = 0; i < n; ++i) { V += ((To - X) * K - V * D) * dt; X += V * dt; } if (Math.Abs(To - X) < 0.0005 && Math.Abs(V) < 0.0005) { X = To; V = 0; } else Clock.Wake(0.25); }
	}

	static class Clock
	{
		public static bool Moves = SystemParameters.ClientAreaAnimation; public static event Action<double> Beat; static TimeSpan last = TimeSpan.Zero; static bool on, live, heard; static readonly System.Diagnostics.Stopwatch run = System.Diagnostics.Stopwatch.StartNew(); static double until; public static bool Always;
		static void Frame(object s, EventArgs e) { TimeSpan t = ((RenderingEventArgs)e).RenderingTime; if (t == last || last != TimeSpan.Zero && (t - last).TotalSeconds < (Always ? 0.029 : 0.0125)) return; double dt = last == TimeSpan.Zero ? 0.016 : Math.Min(0.05, (t - last).TotalSeconds); last = t; if (Beat != null) Beat(dt); if (!Always && run.Elapsed.TotalSeconds > until) Unhook(); }
		static void Hook() { if (on || !live) return; on = true; last = TimeSpan.Zero; CompositionTarget.Rendering += Frame; }
		static void Unhook() { if (!on) return; on = false; last = TimeSpan.Zero; CompositionTarget.Rendering -= Frame; }
		public static void Wake(double s = 1.2) { double e = run.Elapsed.TotalSeconds + s; if (e > until) until = e; Hook(); }
		public static bool Awake { get { return on; } }
		public static void Start() { live = true; if (!heard) { heard = true; InputManager.Current.PreProcessInput += delegate (object o, PreProcessInputEventArgs e) { InputEventArgs i = e.StagingItem.Input; if (live && !(i is QueryCursorEventArgs) && (i is MouseEventArgs || i is KeyEventArgs || i is StylusEventArgs || i is KeyboardFocusChangedEventArgs)) Wake(0.8); }; } Wake(2); }
		public static void Stop() { live = false; Unhook(); }

		public static void Run(double s) { for (double t = 0; t < s; t += 0.016) if (Beat != null) Beat(0.016); }
	}

	static class Paint
	{
		public static Color C(uint v) { return Color.FromRgb((byte)(v >> 16), (byte)(v >> 8), (byte)v); } public static SolidColorBrush B(uint v) { SolidColorBrush b = new SolidColorBrush(C(v)); b.Freeze(); return b; }
		public static SolidColorBrush A(double a, uint v) { Color c = C(v); c.A = (byte)(a * 255); SolidColorBrush b = new SolidColorBrush(c); b.Freeze(); return b; }
public static readonly Brush Back = B(0x0A141E), Panel = B(0x0E1C28), Field = B(0x102A33), FieldUp = B(0x16424C), Inner = B(0x0C2129), Line = B(0x1F4A54), Text = B(0xEBEEF0), Dim = B(0x8295A0), Violet = B(0x0AC8D2), VioletUp = B(0x5BE7EF), Blue = B(0x27C3E0), Pink = B(0x9B6CF0), Lime = B(0x4FD38A), Coral = B(0xE0696B), Good = B(0x4FD38A), Bad = B(0xE0696B), Gold = B(0xC8AA6E), GoldDim = B(0x7A6433), GoldLo = B(0x3A2E14), Teal = B(0x1FB6C8), TealUp = B(0x5BE7EF), TealLo = B(0x0E3942);
		public static TextBlock T(string s, double size, Brush b, bool bold = false) { return new TextBlock { Text = s, FontSize = size, Foreground = b, FontWeight = bold ? FontWeights.SemiBold : FontWeights.Normal, TextWrapping = TextWrapping.Wrap }; }
		public static Geometry Chamfer(double w, double h, double c) { StreamGeometry g = new StreamGeometry(); using (StreamGeometryContext k = g.Open()) { k.BeginFigure(new Point(c, 0), true, true); k.LineTo(new Point(w, 0), true, false); k.LineTo(new Point(w, h - c), true, false); k.LineTo(new Point(w - c, h), true, false); k.LineTo(new Point(0, h), true, false); k.LineTo(new Point(0, c), true, false); } g.Freeze(); return g; }
		public static System.Windows.Media.Effects.DropShadowEffect Shadow(double blur, double depth, double op, uint col = 0x000000) { return new System.Windows.Media.Effects.DropShadowEffect { BlurRadius = blur, ShadowDepth = depth, Direction = 270, Opacity = op, Color = C(col), RenderingBias = System.Windows.Media.Effects.RenderingBias.Quality }; }
		public static LinearGradientBrush VGrad(uint top, uint bot) { LinearGradientBrush g = new LinearGradientBrush(C(top), C(bot), 90); g.Freeze(); return g; }
		public static Style ScrollStyle() { return (Style)XamlReader.Parse("<Style xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation' TargetType='ScrollBar'><Setter Property='Width' Value='9'/><Setter Property='Background' Value='Transparent'/><Setter Property='Template'><Setter.Value><ControlTemplate TargetType='ScrollBar'><Grid Background='Transparent'><Track Name='PART_Track' IsDirectionReversed='True'><Track.Thumb><Thumb><Thumb.Template><ControlTemplate TargetType='Thumb'><Border CornerRadius='4' Background='#3C6C78' Margin='3,2'/></ControlTemplate></Thumb.Template></Thumb></Track.Thumb><Track.IncreaseRepeatButton><RepeatButton Command='ScrollBar.PageDownCommand'><RepeatButton.Template><ControlTemplate TargetType='RepeatButton'><Border Background='Transparent'/></ControlTemplate></RepeatButton.Template></RepeatButton></Track.IncreaseRepeatButton><Track.DecreaseRepeatButton><RepeatButton Command='ScrollBar.PageUpCommand'><RepeatButton.Template><ControlTemplate TargetType='RepeatButton'><Border Background='Transparent'/></ControlTemplate></RepeatButton.Template></RepeatButton></Track.DecreaseRepeatButton></Track></Grid></ControlTemplate></Setter.Value></Setter><Style.Triggers><Trigger Property='Orientation' Value='Horizontal'><Setter Property='Height' Value='9'/><Setter Property='Width' Value='Auto'/></Trigger></Style.Triggers></Style>"); }
		public static ControlTemplate Bare(string type) { return (ControlTemplate)XamlReader.Parse("<ControlTemplate xmlns='http://schemas.microsoft.com/winfx/2006/xaml/presentation' TargetType='" + type +"'><ContentPresenter HorizontalAlignment='{TemplateBinding HorizontalContentAlignment}' VerticalAlignment='{TemplateBinding VerticalContentAlignment}'/></ControlTemplate>"); }
		public static void To(UIElement e, DependencyProperty p, double v, double ms, IEasingFunction f = null, double wait = 0)
		{
			if (!Clock.Moves) { e.BeginAnimation(p, null); e.SetValue(p, v); return; }
			e.BeginAnimation(p, new DoubleAnimation(v, TimeSpan.FromMilliseconds(ms)) { EasingFunction = f ?? new CubicEase { EasingMode = EasingMode.EaseOut }, BeginTime = TimeSpan.FromMilliseconds(wait) });
		}
	}

	class Plate : Button
	{
		public readonly Border Face = new Border { CornerRadius = new CornerRadius(2), BorderThickness = new Thickness(1), SnapsToDevicePixels = true }; public Brush Rest = Paint.Field, Over = Paint.FieldUp, Edge = Paint.Line;
		public Plate() { Template = Paint.Bare("Button"); Cursor = Cursors.Hand; HorizontalContentAlignment = HorizontalAlignment.Stretch; VerticalContentAlignment = VerticalAlignment.Stretch; FocusVisualStyle = null; Content = Face; Loaded += delegate { Dress(); }; MouseEnter += delegate { Dress(); }; MouseLeave += delegate { Dress(); }; GotKeyboardFocus += delegate { Dress(); }; LostKeyboardFocus += delegate { Dress(); }; IsEnabledChanged += delegate { Dress(); }; }
		public virtual void Dress() { Face.Background = IsMouseOver && IsEnabled ? Over : Rest; Face.BorderBrush = IsKeyboardFocused ? Paint.Teal : Edge; Opacity = IsEnabled ? 1 : 0.45; }
		public static Plate Of(string s, double w) { Plate p = new Plate { Width = w, Height = 40 }; TextBlock t = Paint.T(s, 14, Paint.Text); t.HorizontalAlignment = HorizontalAlignment.Center; t.VerticalAlignment = VerticalAlignment.Center; p.Face.Child = t; System.Windows.Automation.AutomationProperties.SetName(p, s); return p; }
	}

	class Squash : ToggleButton
	{
		readonly Border track = new Border { Width = 54, Height = 32, CornerRadius = new CornerRadius(16) }, knob = new Border { Height = 24, Width = 24, CornerRadius = new CornerRadius(12), Background = Brushes.White, HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Center }; readonly TranslateTransform at = new TranslateTransform(); readonly ScaleTransform sq = new ScaleTransform(1, 1, 12, 12); readonly Spring x = new Spring(420, 26), w = new Spring(600, 30), mix = new Spring(260, 32);
		public Squash(string s, bool on)
		{
			Template = Paint.Bare("ToggleButton"); FocusVisualStyle = null; Cursor = Cursors.Hand; IsChecked = on; HorizontalContentAlignment = HorizontalAlignment.Left; System.Windows.Automation.AutomationProperties.SetName(this, s); TransformGroup g = new TransformGroup(); g.Children.Add(sq); g.Children.Add(at); knob.RenderTransform = g; track.Child = knob; track.BorderThickness = new Thickness(1);
			StackPanel p = new StackPanel { Orientation = Orientation.Horizontal, Background = Brushes.Transparent }; p.Children.Add(track); TextBlock t = Paint.T(s, 14.5, Paint.Text); t.VerticalAlignment = VerticalAlignment.Center; t.Margin = new Thickness(14, 0, 0, 0); p.Children.Add(t); Content = p; x.X = x.To = on ? 1 : 0; mix.X = mix.To = x.X; w.X = w.To = 24; Clock.Beat += Step; Step(0);
		}
		void Step(double dt)
		{
			bool on = IsChecked == true; x.To = mix.To = on ? 1 : 0; w.To = IsPressed ? 31 : 24; x.Step(dt); w.Step(dt); mix.Step(dt); double fast = Math.Min(0.34, Math.Abs(x.V) * 0.045); knob.Width = Math.Max(18, w.X + fast * 22); sq.ScaleY = 1 - fast; double m = Math.Max(0, Math.Min(1, mix.X)); at.X = 3 + (54 - 8 - knob.Width) * x.X;
			Color a = Paint.C(0x274049), b = Paint.C(0x1FB6C8); track.Background = new SolidColorBrush(Color.FromRgb((byte)(a.R + (b.R - a.R) * m), (byte)(a.G + (b.G - a.G) * m), (byte)(a.B + (b.B - a.B) * m))); track.BorderBrush = IsKeyboardFocused ? Paint.Gold : Brushes.Transparent;
		}
	}

	class Hold : Button
	{
		readonly Border face = new Border { CornerRadius = new CornerRadius(24), ClipToBounds = false }, fill = new Border { HorizontalAlignment = HorizontalAlignment.Left, CornerRadius = new CornerRadius(24) }; readonly TextBlock text; readonly TranslateTransform move = new TranslateTransform(), textMove = new TranslateTransform(); readonly ScaleTransform press = new ScaleTransform(1, 1);
		readonly Spring mx = new Spring(190, 17), my = new Spring(190, 17), size = new Spring(150, 21), full = new Spring(60, 16), sc = new Spring(500, 28); readonly double small, wide; double held, shown; bool down, keyed, fired; public bool Asks = true, Works, Magnet = true; readonly bool bMain; public double Seconds = 1.0, Part; string words; public event Action Done; public Brush Ground, Ink;
		static readonly Brush Dark = Paint.B(0x06222A);
		public Hold(string s, double w, double h, double most, bool main)
		{
			small = w; wide = most; bMain = main; Template = Paint.Bare("Button"); FocusVisualStyle = null; Cursor = Cursors.Hand; Height = h; Width = w; HorizontalContentAlignment = HorizontalAlignment.Stretch; VerticalContentAlignment = VerticalAlignment.Stretch; words = s; Ground = main ? (Brush)Paint.VGrad(0x58E2EC, 0x149FB3) : Paint.Inner; Ink = main ? Paint.B(0xBFF6FB) : Paint.B(0xB9423F);
			text = Paint.T(s, main ? 17 : 14, main ? Paint.B(0x06222A) : Paint.Text, main); text.HorizontalAlignment = HorizontalAlignment.Center; text.VerticalAlignment = VerticalAlignment.Center; text.RenderTransform = textMove; text.TextWrapping = TextWrapping.NoWrap; Grid g = new Grid(); face.CornerRadius = fill.CornerRadius = new CornerRadius(8); face.Background = Ground; face.BorderThickness = new Thickness(1); fill.Background = Ink; g.Children.Add(face); g.Children.Add(fill); g.Children.Add(text);
			g.SizeChanged += delegate { g.Clip = new RectangleGeometry(new Rect(0, 0, g.ActualWidth, g.ActualHeight), 8, 8); }; Content = g; TransformGroup t = new TransformGroup(); t.Children.Add(press); t.Children.Add(move); RenderTransform = t; RenderTransformOrigin = new Point(0.5, 0.5); size.X = size.To = w; sc.X = sc.To = 1; Name_(s);
			PreviewMouseLeftButtonDown += delegate { if (IsEnabled) down = true; }; PreviewMouseLeftButtonUp += delegate { down = false; }; LostMouseCapture += delegate { down = false; }; MouseLeave += delegate { if (Asks) down = false; }; PreviewKeyDown += delegate(object o, KeyEventArgs e) { if (e.Key == Key.Space || e.Key == Key.Enter) { if (Asks) { keyed = true; e.Handled = true; } } }; PreviewKeyUp += delegate(object o, KeyEventArgs e) { if (e.Key == Key.Space || e.Key == Key.Enter) keyed = false; }; LostKeyboardFocus += delegate { keyed = false; };
			Click += delegate { if (!Asks && !Works && Done != null) Done(); }; Clock.Beat += Step;
		}
		void Name_(string s) { System.Windows.Automation.AutomationProperties.SetName(this, s); }
		public string Words { get { return words; } set { if (words == value) return; words = value; text.Text = value; Name_(value); } }

		public void Work() { Works = true; Asks = false; Cursor = Cursors.Arrow; size.To = wide; Part = 0; shown = 0; full.X = full.To = 0; held = 0; }
		public void Rest(string s, bool asks) { Works = false; Asks = asks; Cursor = Cursors.Hand; size.To = small; Part = 0; held = 0; fired = false; down = keyed = false; Words = s; }
		void Step(double dt)
		{
			if (!IsVisible) return; bool push = (down || keyed) && IsEnabled; if (push || held > 0) Clock.Wake(0.25); if (Asks) { held = push && !fired ? Math.Min(1, held + dt / Seconds) : Math.Max(0, held - dt * 2.6); if (!push) fired = false; if (held >= 1 && !fired) { fired = true; held = 0; if (Done != null) Done(); } }
			full.To = Part; full.Step(dt); shown = Works ? Math.Max(shown, Math.Min(1, full.X)) : Asks ? held : 0; face.Background = Works ? Paint.TealLo : Ground; if (bMain) text.Foreground = Works ? Paint.Text : Dark; fill.Background = Works ? Paint.Teal : Ink; size.Step(dt); Width = Math.Max(small * 0.9, size.X); sc.To = push && !Works ? 0.965 : 1; sc.Step(dt); press.ScaleX = press.ScaleY = sc.X;
			double ax = 0, ay = 0; if (Magnet && !Works && IsEnabled && IsHitTestVisible) { Point p = Mouse.GetPosition(this); double cx = p.X - ActualWidth / 2, cy = p.Y - ActualHeight / 2, ox = Math.Max(0, Math.Abs(cx) - ActualWidth / 2), oy = Math.Max(0, Math.Abs(cy) - ActualHeight / 2), far = Math.Sqrt(ox * ox + oy * oy); if (far < 70) { double k = 1 - far / 70; ax = cx * 0.16 * k; ay = cy * 0.28 * k; } }
			mx.To = Math.Max(-16, Math.Min(16, ax)); my.To = Math.Max(-9, Math.Min(9, ay)); mx.Step(dt); my.Step(dt); move.X = mx.X; move.Y = my.X; textMove.X = mx.X * 0.35; textMove.Y = my.X * 0.35; fill.Width = Math.Max(0, Width * shown); fill.Opacity = shown > 0.002 ? 1 : 0; Opacity = IsEnabled ? 1 : 0.42; face.BorderBrush = bMain ? Paint.Teal : (Works ? Paint.Line : (IsKeyboardFocused ? Paint.Teal : Paint.Line)); face.BorderThickness = new Thickness(bMain ? 2 : 1);
		}
	}

	class Steps : Grid
	{
		readonly Border pill = new Border { CornerRadius = new CornerRadius(8), Background = Paint.Inner, VerticalAlignment = VerticalAlignment.Top, Margin = new Thickness(18, 0, 18, 0) }, mark = new Border { Background = Paint.Violet, Width = 3, HorizontalAlignment = HorizontalAlignment.Right, VerticalAlignment = VerticalAlignment.Top, CornerRadius = new CornerRadius(1.5) }; readonly List<Plate> all = new List<Plate>(); readonly List<Path> signs = new List<Path>(); readonly List<TextBlock> words = new List<TextBlock>(); readonly Spring l = new Spring(230, 26), r = new Spring(230, 26); const double H = 52; public int At; public event Action<int> Chosen;
		public Steps(string[] names, string[] draw)
		{
			Children.Add(pill); Children.Add(mark); StackPanel g = new StackPanel(); Children.Add(g);
			for (int i = 0; i < names.Length; ++i) { int n = i; Plate p = new Plate { Height = H, Rest = Brushes.Transparent, Over = Brushes.Transparent, Edge = Brushes.Transparent, Margin = new Thickness(18, 0, 18, 0) }; Path s = new Path { Data = Geometry.Parse(draw[i]), Width = 18, Height = 18, Stretch = Stretch.Uniform, Margin = new Thickness(14, 0, 14, 0) }; TextBlock t = Paint.T(names[i], 14.5, Paint.Dim); t.VerticalAlignment = VerticalAlignment.Center; StackPanel h = new StackPanel { Orientation = Orientation.Horizontal }; h.Children.Add(s); h.Children.Add(t); p.Face.Child = h; System.Windows.Automation.AutomationProperties.SetName(p, names[i]); p.Click += delegate { Go(n); }; g.Children.Add(p); all.Add(p); signs.Add(s); words.Add(t); }
			l.X = l.To = 0; r.X = r.To = H; Clock.Beat += Step; Dress();
		}
		void Dress() { for (int i = 0; i < all.Count; ++i) { signs[i].Fill = i == At ? Paint.VioletUp : Paint.Dim; words[i].Foreground = i == At ? Paint.Text : Paint.Dim; } }
		public void Go(int n) { if (n < 0 || n >= all.Count) return; bool on = n > At; At = n; l.K = on ? 150 : 330; r.K = on ? 330 : 150; l.D = on ? 23 : 31; r.D = on ? 31 : 23; l.To = n * H; r.To = l.To + H; Dress(); if (Chosen != null) Chosen(n); }
		public void Allow(int n, bool b) { all[n].IsEnabled = b; }
		void Step(double dt) { l.Step(dt); r.Step(dt); double h = Math.Max(8, r.X - l.X); pill.Height = Math.Max(8, h - 8); pill.Margin = new Thickness(18, l.X + 4, 18, 0); mark.Height = Math.Max(4, h - 22); mark.Margin = new Thickness(0, l.X + 11, 0, 0); }
	}

	class Under : Grid
	{
		readonly StackPanel g = new StackPanel { Orientation = Orientation.Horizontal }; readonly Border line = new Border { Height = 2, Background = Paint.Violet, HorizontalAlignment = HorizontalAlignment.Left, VerticalAlignment = VerticalAlignment.Bottom }; readonly Spring x = new Spring(220, 26), w = new Spring(220, 26); int at; bool set;
		public Under(params string[] s) { foreach (string a in s) { TextBlock t = Paint.T(a, 13.5, Paint.Dim); t.Margin = new Thickness(0, 0, 26, 0); t.VerticalAlignment = VerticalAlignment.Center; g.Children.Add(t); } Children.Add(g); Children.Add(line); Clock.Beat += Step; Go(0); }
		public void Go(int n) { at = n; for (int i = 0; i < g.Children.Count; ++i) ((TextBlock)g.Children[i]).Foreground = i == n ? Paint.Text : Paint.Dim; }
		void Step(double dt) { FrameworkElement e = (FrameworkElement)g.Children[at]; if (e.ActualWidth < 1 || !IsVisible) return; x.To = e.TranslatePoint(new Point(0, 0), this).X; w.To = e.ActualWidth; if (!set) { set = true; x.X = x.To; w.X = w.To; } x.Step(dt); w.Step(dt); line.Width = Math.Max(1, w.X); line.Margin = new Thickness(Math.Max(0, x.X), 0, 0, 0); }
	}

	class Rows : Canvas
	{
		class Row { public Border Bar; public TextBlock Name, Value; public Spring W = new Spring(120, 20); } readonly List<Row> all = new List<Row>(); readonly List<UIElement> grid = new List<UIElement>(); readonly double left, wide, step; readonly string unit; double top;
		public Rows(double w, double names, double rowStep, string u) { Width = w; left = names; wide = w - names - 44; step = rowStep; unit = u; Clock.Beat += Step; }
		public void Set(string[] n, double[] v, Brush[] b)
		{
			Children.Clear(); all.Clear(); double m = 0; foreach (double x in v) m = Math.Max(m, x); double[] nice = { 4, 8, 12, 16, 20, 24, 32, 40, 60, 80, 120, 160, 240, 400, 800, 1600, 3200 }; top = 3200; foreach (double x in nice) if (x >= m) { top = x; break; } Height = n.Length * step + 24;
			for (int i = 0; i <= 4; ++i) { double x = left + wide * i / 4; Children.Add(new Border { Width = 1, Height = n.Length * step, Background = Paint.B(0x34353F) }); SetLeft(Children[Children.Count - 1], x); TextBlock t = Paint.T((top * i / 4).ToString("0") + (i == 4 ? " " + unit : ""), 12, Paint.Dim); t.Width = 60; t.TextAlignment = TextAlignment.Center; Children.Add(t); SetLeft(t, x - 30); SetTop(t, n.Length * step + 7); }
			for (int i = 0; i < n.Length; ++i) { Row r = new Row(); r.Name = Paint.T(n[i], 13, Paint.Dim); r.Name.Width = left - 14; r.Name.TextAlignment = TextAlignment.Right; r.Name.TextWrapping = TextWrapping.NoWrap; r.Name.TextTrimming = TextTrimming.CharacterEllipsis; r.Bar = new Border { Height = Math.Min(26, step - 12), CornerRadius = new CornerRadius(7), Background = b[i] }; r.Value = Paint.T(v[i].ToString(v[i] < 10 ? "0.#" : "0"), 12.5, Paint.Text, true); double y = i * step + step / 2; Children.Add(r.Name); SetTop(r.Name, y - 9); Children.Add(r.Bar); SetLeft(r.Bar, left); SetTop(r.Bar, y - r.Bar.Height / 2); Children.Add(r.Value); SetTop(r.Value, y - 9); r.W.To = wide * v[i] / top; all.Add(r); }
		}
		void Step(double dt) { if (!IsVisible) return; foreach (Row r in all) { r.W.Step(dt); r.Bar.Width = Math.Max(5, r.W.X); SetLeft(r.Value, left + r.Bar.Width + 8); } }
	}

	class Ring : Grid
	{
		readonly Path[] p; readonly Spring[] s; const double R = 74, T = 16;
		public Ring(params Brush[] b) { Width = Height = 2 * R + T; p = new Path[b.Length]; s = new Spring[b.Length]; for (int i = 0; i < b.Length; ++i) { p[i] = new Path { Stroke = b[i], StrokeThickness = T, StrokeStartLineCap = PenLineCap.Flat }; s[i] = new Spring(70, 15); Children.Add(p[i]); } Clock.Beat += Step; }
		public void Set(params double[] v) { double sum = 0; foreach (double x in v) sum += Math.Max(0, x); for (int i = 0; i < s.Length; ++i) s[i].To = sum > 0 ? Math.Max(0, v[i]) / sum : 0; }
		void Step(double dt)
		{
			if (!IsVisible) return; double a = 0, c = R + T / 2; for (int i = 0; i < p.Length; ++i) { s[i].Step(dt); double f = Math.Max(0, Math.Min(1, s[i].X)), g = 0.012, x = a + g / 2, y = a + f - g / 2; a += f; if (y - x < 0.002) { p[i].Data = null; continue; } y = Math.Min(y, x + 0.9995); Func<double, Point> at = q => new Point(c + R * Math.Sin(q * 2 * Math.PI), c - R * Math.Cos(q * 2 * Math.PI)); StreamGeometry m = new StreamGeometry(); using (StreamGeometryContext k = m.Open()) { k.BeginFigure(at(x), false, false); k.ArcTo(at(y), new Size(R, R), 0, y - x > 0.5, SweepDirection.Clockwise, true, false); } m.Freeze(); p[i].Data = m; }
		}
	}

	class Speed : Canvas
	{
		const int N = 16; readonly Border[] bar = new Border[N]; readonly Spring[] h = new Spring[N]; readonly TextBlock[] mark = new TextBlock[5], under = new TextBlock[N]; readonly double[] v = new double[N]; readonly Brush[] b = new Brush[N]; readonly double tall, left = 52; double top = 100; int count;
		public Speed(double w, double t)
		{
			Width = w; Height = t + 26; tall = t; for (int i = 0; i < 5; ++i) { mark[i] = Paint.T("", 12, Paint.Dim); Children.Add(mark[i]); SetTop(mark[i], tall * (1 - i / 4.0) - 9); } double s = (w - left) / N; for (int i = 0; i < N; ++i) { Children.Add(new Border { Width = 1, Height = tall, Background = Paint.B(0x2F303A) }); SetLeft(Children[Children.Count - 1], left + s * (i + 1)); h[i] = new Spring(160, 21); bar[i] = new Border { Width = s * 0.56, CornerRadius = new CornerRadius(5) }; Children.Add(bar[i]); SetLeft(bar[i], left + s * (i + 0.22)); under[i] = Paint.T("", 11.5, Paint.Dim); under[i].Width = s; under[i].TextAlignment = TextAlignment.Center; Children.Add(under[i]); SetLeft(under[i], left + s * i); SetTop(under[i], tall + 7); } Scale(); Clock.Beat += Step;
		}
		void Scale() { double m = 0; foreach (double x in v) m = Math.Max(m, x); double[] nice = { 100, 200, 400, 600, 800, 1200, 1600, 2400, 3200, 4800, 8000 }; top = 8000; foreach (double x in nice) if (x >= m) { top = x; break; } for (int i = 0; i < 5; ++i) mark[i].Text = (top * i / 4).ToString("0"); }
		public void Clear() { count = 0; for (int i = 0; i < N; ++i) { v[i] = 0; b[i] = null; under[i].Text = ""; } Scale(); }
		public void Add(double mb, Brush c) { if (count >= N) { for (int i = 1; i < N; ++i) { v[i - 1] = v[i]; b[i - 1] = b[i]; h[i - 1].X = h[i].X; h[i - 1].V = h[i].V; } h[N - 1].X = 0; h[N - 1].V = 0; } int at = Math.Min(count, N - 1); v[at] = mb; b[at] = c; ++count; Scale(); for (int i = 0; i < N; ++i) under[i].Text = i < count ? (Math.Max(0, count - N) + i + 1).ToString() : ""; }
		void Step(double dt) { if (!IsVisible) return; for (int i = 0; i < N; ++i) { h[i].To = tall * Math.Min(1, v[i] / top); h[i].Step(dt); double x = b[i] == null ? 0 : Math.Max(4, h[i].X); bar[i].Height = x; bar[i].Background = b[i]; SetTop(bar[i], tall - x); } }
	}

	class Spark : Grid
	{
		readonly Path line = new Path { StrokeThickness = 1.8, StrokeLineJoin = PenLineJoin.Round }, shade = new Path(); readonly List<double> v = new List<double>();
		public Spark(uint c) { Width = 58; Height = 34; line.Stroke = Paint.B(c); Color a = Paint.C(c), z = a; a.A = 110; z.A = 0; LinearGradientBrush b = new LinearGradientBrush(a, z, 90); b.Freeze(); shade.Fill = b; Children.Add(shade); Children.Add(line); HorizontalAlignment = HorizontalAlignment.Right; VerticalAlignment = VerticalAlignment.Top; Margin = new Thickness(0, 34, -4, 0); }
		public void Clear() { v.Clear(); line.Data = shade.Data = null; }
		public void Add(double x) { v.Add(x); if (v.Count > 40) v.RemoveAt(0); if (v.Count < 2) return; double m = 0.0001; foreach (double y in v) m = Math.Max(m, y); for (int k = 0; k < 2; ++k) { StreamGeometry g = new StreamGeometry(); using (StreamGeometryContext c = g.Open()) { Func<int, Point> at = i => new Point(58.0 * i / (v.Count - 1), 32 - 29 * v[i] / m); c.BeginFigure(k == 0 ? at(0) : new Point(0, 34), k == 1, k == 1); if (k == 1) c.LineTo(at(0), false, false); for (int i = 1; i < v.Count; ++i) c.LineTo(at(i), k == 0, true); if (k == 1) c.LineTo(new Point(58, 34), false, false); } g.Freeze(); if (k == 0) line.Data = g; else shade.Data = g; } }
	}

	class Menu_ : Canvas
	{
		readonly Border box = new Border { CornerRadius = new CornerRadius(12), Background = Paint.B(0x2E2F39), BorderBrush = Paint.Line, BorderThickness = new Thickness(1), Padding = new Thickness(5) }; readonly ScaleTransform sc = new ScaleTransform(1, 1); readonly StackPanel list = new StackPanel(); UIElement from; public bool Open;
		public Menu_() { Background = Brushes.Transparent; Visibility = Visibility.Collapsed; box.Child = list; box.RenderTransform = sc; box.Effect = new System.Windows.Media.Effects.DropShadowEffect { BlurRadius = 24, ShadowDepth = 6, Opacity = 0.5 }; Children.Add(box); MouseLeftButtonDown += delegate(object s, MouseButtonEventArgs e) { if (e.OriginalSource == this) Close(); }; PreviewKeyDown += delegate(object s, KeyEventArgs e) { if (e.Key == Key.Escape) { Close(); e.Handled = true; } else if (e.Key == Key.Down || e.Key == Key.Up) { UIElement f = Keyboard.FocusedElement as UIElement; if (f != null) f.MoveFocus(new TraversalRequest(e.Key == Key.Down ? FocusNavigationDirection.Next : FocusNavigationDirection.Previous)); e.Handled = true; } }; KeyboardNavigation.SetTabNavigation(list, KeyboardNavigationMode.Cycle); }

		public void Show(FrameworkElement at, IList<string> names, IList<string> notes, int now, Action<int> pick, bool focus)
		{
			from = at; list.Children.Clear(); double w = Math.Max(260, at.ActualWidth); Plate first = null;
			for (int i = 0; i < names.Count; ++i)
			{
				int n = i; Plate p = new Plate { Rest = i == now ? Paint.A(0.45, 0x7B40F2) : (Brush)Brushes.Transparent, Edge = Brushes.Transparent }; p.Face.CornerRadius = new CornerRadius(8); p.Face.Padding = new Thickness(12, 8, 12, 8); StackPanel s = new StackPanel(); TextBlock t = Paint.T(names[i], 14, Paint.Text); t.TextTrimming = TextTrimming.CharacterEllipsis; t.TextWrapping = TextWrapping.NoWrap; s.Children.Add(t); if (notes != null) s.Children.Add(Paint.T(notes[i], 12, Paint.Dim)); p.Face.Child = s; System.Windows.Automation.AutomationProperties.SetName(p, names[i]);
				p.Click += delegate { Close(); pick(n); }; list.Children.Add(p); if (i == now || first == null) first = p;
			}
			box.Width = w; Visibility = Visibility.Visible; Open = true; UpdateLayout(); Point a = at.TranslatePoint(new Point(0, 0), this); double h = box.ActualHeight; bool up = a.Y + at.ActualHeight + 6 + h > ActualHeight - 8 && a.Y - 6 - h > 0; double x = Math.Max(8, Math.Min(a.X, ActualWidth - w - 8)), y = up ? a.Y - 6 - h : a.Y + at.ActualHeight + 6; SetLeft(box, x); SetTop(box, y);
			Point m = Mouse.GetPosition(at); double ox = at.IsMouseOver ? a.X + m.X - x : a.X - x + Math.Min(40, at.ActualWidth / 2); box.RenderTransformOrigin = new Point(Math.Max(0, Math.Min(1, ox / w)), up ? 1 : 0);
			if (Clock.Moves) { DoubleAnimation d = new DoubleAnimation(0.72, 1, TimeSpan.FromMilliseconds(260)) { EasingFunction = new BackEase { Amplitude = 0.35, EasingMode = EasingMode.EaseOut } }; sc.BeginAnimation(ScaleTransform.ScaleXProperty, d); sc.BeginAnimation(ScaleTransform.ScaleYProperty, d); box.BeginAnimation(OpacityProperty, new DoubleAnimation(0, 1, TimeSpan.FromMilliseconds(130))); }
			if (focus && first != null) first.Focus();
		}
		public void Close() { if (!Open) return; Open = false; if (!Clock.Moves) { Visibility = Visibility.Collapsed; } else { DoubleAnimation d = new DoubleAnimation(0.9, TimeSpan.FromMilliseconds(110)); DoubleAnimation o = new DoubleAnimation(0, TimeSpan.FromMilliseconds(110)); o.Completed += delegate { if (!Open) Visibility = Visibility.Collapsed; }; sc.BeginAnimation(ScaleTransform.ScaleXProperty, d); sc.BeginAnimation(ScaleTransform.ScaleYProperty, d); box.BeginAnimation(OpacityProperty, o); } if (IsKeyboardFocusWithin && from != null) from.Focus(); }
	}

	class Finder : Grid
	{
		readonly Border face = new Border { CornerRadius = new CornerRadius(8), Background = Paint.Panel, BorderBrush = Paint.Panel, BorderThickness = new Thickness(1) }; public readonly TextBox Box = new TextBox { BorderThickness = new Thickness(0), Background = Brushes.Transparent, Foreground = Paint.Text, CaretBrush = Paint.Text, FontSize = 14, VerticalContentAlignment = VerticalAlignment.Center, Margin = new Thickness(44, 0, 12, 0), Visibility = Visibility.Collapsed }; readonly TextBlock hint = Paint.T("Search your drives for the folder", 14, Paint.Dim); readonly Plate lens = new Plate { Width = 44, Height = 44, HorizontalAlignment = HorizontalAlignment.Left, Rest = Brushes.Transparent, Edge = Brushes.Transparent }; readonly Spring w = new Spring(210, 23); readonly double most; public bool Open; public event Action Opened;
		public Finder(double wide)
		{
			most = wide; Height = 44; Width = 44; HorizontalAlignment = HorizontalAlignment.Left; hint.Margin = new Thickness(47, 0, 0, 0); hint.VerticalAlignment = VerticalAlignment.Center; hint.IsHitTestVisible = false; hint.TextWrapping = TextWrapping.NoWrap; hint.Opacity = 0; Path p = new Path { Data = Geometry.Parse("M 6.5,0.8 A 5.7,5.7 0 1 1 6.49,0.8 M 10.7,10.7 L 15.4,15.4"), Stroke = Paint.Text, StrokeThickness = 1.8, StrokeStartLineCap = PenLineCap.Round, StrokeEndLineCap = PenLineCap.Round, HorizontalAlignment = HorizontalAlignment.Center, VerticalAlignment = VerticalAlignment.Center }; lens.Face.CornerRadius = new CornerRadius(8); lens.Face.Child = p; ClipToBounds = true;
			System.Windows.Automation.AutomationProperties.SetName(lens, "Search for the game folder"); System.Windows.Automation.AutomationProperties.SetName(Box, "Name of the folder"); lens.ToolTip = "Search for the game folder"; Children.Add(face); Children.Add(hint); Children.Add(Box); Children.Add(lens); w.X = w.To = 44; lens.Click += delegate { Set(!Open); }; Box.TextChanged += delegate { hint.Visibility = Box.Text == "" ? Visibility.Visible : Visibility.Collapsed; }; Box.PreviewKeyDown += delegate(object s, KeyEventArgs e) { if (e.Key == Key.Escape) { Set(false); lens.Focus(); e.Handled = true; } }; Clock.Beat += Step;
		}
		public void Set(bool o) { if (Open == o) return; Open = o; w.To = o ? most : 44; Box.Visibility = o ? Visibility.Visible : Visibility.Collapsed; Paint.To(hint, OpacityProperty, o ? 1 : 0, o ? 220 : 90, null, o ? 120 : 0); if (o) { Box.Focus(); if (Opened != null) Opened(); } else Box.Text = ""; }
		void Step(double dt) { w.Step(dt); Width = Math.Max(44, w.X); face.BorderBrush = Box.IsKeyboardFocused ? Paint.Violet : Paint.Panel; }
	}

	class Bones : Grid
	{
		readonly StackPanel grey = new StackPanel(), real = new StackPanel(); readonly LinearGradientBrush sheen = new LinearGradientBrush { StartPoint = new Point(0, 0), EndPoint = new Point(1, 0) }; double t; bool busy;
		public Bones() { MinHeight = 60; sheen.GradientStops.Add(new GradientStop(Paint.C(0x30313C), 0)); sheen.GradientStops.Add(new GradientStop(Paint.C(0x4A4B58), 0.5)); sheen.GradientStops.Add(new GradientStop(Paint.C(0x30313C), 1)); foreach (double w in new double[] { 190, 420 }) grey.Children.Add(new Border { Width = w, Height = 13, CornerRadius = new CornerRadius(6.5), Background = sheen, HorizontalAlignment = HorizontalAlignment.Left, Margin = new Thickness(0, 5, 0, 7) }); grey.Opacity = 0; Children.Add(grey); Children.Add(real); Clock.Beat += Step; }
		public void Wait() { if (busy) return; busy = true; Clock.Wake(); real.Children.Clear(); Paint.To(grey, OpacityProperty, 1, 160); }
		public void Give(params TextBlock[] lines)
		{
			bool was = busy; busy = false; real.Children.Clear(); Paint.To(grey, OpacityProperty, 0, 260); double d = 0; foreach (TextBlock l in lines) { l.Margin = new Thickness(0, 1, 0, 4); real.Children.Add(l); if (!was || !Clock.Moves) continue; TranslateTransform m = new TranslateTransform(); l.RenderTransform = m; l.Opacity = 0; Paint.To(l, OpacityProperty, 1, 300, null, d); m.BeginAnimation(TranslateTransform.YProperty, new DoubleAnimation(7, 0, TimeSpan.FromMilliseconds(340)) { EasingFunction = new CubicEase { EasingMode = EasingMode.EaseOut }, BeginTime = TimeSpan.FromMilliseconds(d) }); d += 80; }
		}
		void Step(double dt) { if (!busy) return; Clock.Wake(0.25); t = Clock.Moves ? (t + dt * 0.85) % 1.6 : 0.5; sheen.GradientStops[0].Offset = t - 0.6; sheen.GradientStops[1].Offset = t - 0.3; sheen.GradientStops[2].Offset = t; }
	}

	class Tilt : Grid
	{
		readonly Spring rx = new Spring(130, 11), ry = new Spring(130, 11), up = new Spring(170, 18); readonly SkewTransform skew = new SkewTransform(); readonly ScaleTransform sc = new ScaleTransform(1, 1); readonly RotateTransform rot = new RotateTransform(); readonly TranslateTransform tr = new TranslateTransform(); Point last; bool had; double vx, vy; public readonly TranslateTransform Deep = new TranslateTransform();
		public Tilt() { RenderTransformOrigin = new Point(0.5, 0.5); TransformGroup g = new TransformGroup(); g.Children.Add(skew); g.Children.Add(rot); g.Children.Add(sc); g.Children.Add(tr); RenderTransform = g; Clock.Beat += Step; }
		void Step(double dt)
		{
			UIElement home = Parent as UIElement; if (home == null) return; Point p = Mouse.GetPosition(home); bool on = IsMouseOver; if (on && had && dt > 0) { vx = vx * 0.75 + (p.X - last.X) / dt * 0.25; vy = vy * 0.75 + (p.Y - last.Y) / dt * 0.25; } else { vx *= 0.8; vy *= 0.8; } had = on; last = p;
			ry.To = Math.Max(-7, Math.Min(7, vx / 130)); rx.To = Math.Max(-5, Math.Min(5, vy / 160)); up.To = on ? 1 : 0; rx.Step(dt); ry.Step(dt); up.Step(dt); skew.AngleX = -ry.X * 0.55; skew.AngleY = ry.X * 0.45; rot.Angle = ry.X * 0.28; sc.ScaleX = (1 + up.X * 0.018) * (1 - Math.Abs(ry.X) * 0.006); sc.ScaleY = (1 + up.X * 0.018) * (1 - Math.Abs(rx.X) * 0.007); tr.Y = rx.X * 0.9; tr.X = ry.X * 0.8; Deep.X = -ry.X * 1.6; Deep.Y = -rx.X * 1.6;
		}
	}

	class Soul : Grid
	{
		const double W = 170, H = 154; const int N = 22, Sparks = 18, Tongues = 7; readonly Path[] tongue = new Path[Tongues]; readonly Path back = new Path(), front = new Path(), core = new Path(); readonly Ellipse glow = new Ellipse { Width = 240, Height = 200, IsHitTestVisible = false }; readonly Ellipse[] spark = new Ellipse[Sparks]; readonly double[] age = new double[Sparks], sx = new double[Sparks]; readonly Random rnd = new Random(7);
		static readonly double[] Px = { 85, 62, 108, 46, 124, 73, 98 }, Pw = { 27, 21, 21, 15, 15, 16, 16 }, Ph = { 142, 104, 112, 66, 72, 124, 118 };
		readonly Spring level = new Spring(28, 9), wave = new Spring(34, 2.6), flare = new Spring(60, 6); double t = 3; public double Part; public bool Full;
		static Brush Fade(uint a, double top, double mid, double foot) { Color c = Paint.C(a); LinearGradientBrush g = new LinearGradientBrush { StartPoint = new Point(0, 0), EndPoint = new Point(0, 1) }; foreach (double[] q in new double[][] { new double[] { top, 0 }, new double[] { mid, 0.55 }, new double[] { foot, 1 } }) { c.A = (byte)(255 * q[0]); g.GradientStops.Add(new GradientStop(c, q[1])); } g.Freeze(); return g; }
		public Soul()
		{
			Width = W; Height = H; Background = Brushes.Transparent; RadialGradientBrush r = new RadialGradientBrush(Color.FromArgb(150, 150, 105, 255), Color.FromArgb(0, 123, 64, 242)); r.Freeze(); glow.Fill = r; Canvas far = new Canvas { Width = W, Height = H, IsHitTestVisible = false }; Canvas.SetLeft(glow, W / 2 - 120); Canvas.SetTop(glow, -6); far.Children.Add(glow); for (int i = 0; i < Tongues; ++i) { tongue[i] = new Path { Fill = Fade(i == 0 ? 0xC9ADFFu : i % 2 == 1 ? 0x8E5AFAu : 0xA67BFFu, 0.05, 0.42, 0.62), Effect = null }; far.Children.Add(tongue[i]); } far.Effect = new System.Windows.Media.Effects.BlurEffect { Radius = 5 }; Children.Add(far);
			Geometry g = Geometry.Parse("M 85,2 C 90,2 93,5 93,9.5 C 93,13 91,15.5 88.6,16.6 L 88.6,37 C 100,37 112,35 121,30 L 123.5,34 C 118,42 106,46 95,47 L 92.6,132 L 85,152 L 77.4,132 L 75,47 C 64,46 52,42 46.5,34 L 49,30 C 58,35 70,37 81.4,37 L 81.4,16.6 C 79,15.5 77,13 77,9.5 C 77,5 80,2 85,2 Z"); g.Freeze(); LinearGradientBrush iron = new LinearGradientBrush(Paint.C(0x5B5D6B), Paint.C(0x34353F), 0); iron.Freeze(); Children.Add(new Path { Data = g, Fill = iron });
			Canvas sea = new Canvas { Width = W, Height = H, Clip = g }; back.Fill = Paint.A(0.6, 0x7B40F2); LinearGradientBrush l = new LinearGradientBrush(Paint.C(0xF2EAFF), Paint.C(0x8B52FF), 90); l.Freeze(); front.Fill = l; sea.Children.Add(back); sea.Children.Add(front); Children.Add(sea);
			Children.Add(new Path { Data = Geometry.Parse("M 85,50 L 85,128"), Stroke = Paint.A(0.35, 0x17171D), StrokeThickness = 2.6, StrokeStartLineCap = PenLineCap.Round, StrokeEndLineCap = PenLineCap.Triangle }); Children.Add(new Path { Data = Geometry.Parse("M 81.6,21 L 88.4,24 M 81.6,26 L 88.4,29 M 81.6,31 L 88.4,34"), Stroke = Paint.A(0.4, 0x17171D), StrokeThickness = 1.5 }); Children.Add(new Path { Data = g, Stroke = Paint.B(0xB9A3EE), StrokeThickness = 1.3, StrokeLineJoin = PenLineJoin.Round }); core.Fill = Fade(0xE4D6FF, 0, 0.3, 0.5); core.Effect = new System.Windows.Media.Effects.BlurEffect { Radius = 8 }; Children.Add(core);
			Canvas up = new Canvas { Width = W, Height = H, IsHitTestVisible = false }; for (int i = 0; i < Sparks; ++i) { double d = 1.8 + rnd.NextDouble() * 2.6; spark[i] = new Ellipse { Width = d, Height = d, Fill = Paint.B(0xDCCBFF), Opacity = 0 }; age[i] = rnd.NextDouble(); sx[i] = 40 + rnd.NextDouble() * 90; up.Children.Add(spark[i]); } Children.Add(up); MouseEnter += delegate { wave.V += 40; flare.V += 1.6; }; MouseLeftButtonDown += delegate { wave.V += 90; flare.V += 4; }; Clock.Beat += Step;
		}

		Geometry Flame(double x, double y, double w, double h, double wild, double ph)
		{
			Func<double, int, Point> at = (u, s) => { double k = w * Math.Pow(Math.Max(0, Math.Sin(Math.PI * Math.Pow(u, 0.5))), 0.9) * (1 - 0.45 * u), sway = u * u * wild * (9 * Math.Sin(t * 2.2 + ph + u * 4) + 5 * Math.Sin(t * 4.1 + ph * 2 + u * 7)), lick = u * wild * 4 * Math.Sin(t * 5 + ph + s * 1.4 + u * 11) * Math.Sin(Math.PI * u); return new Point(x + sway + s * k + lick, y - h * u); };
			StreamGeometry g = new StreamGeometry(); using (StreamGeometryContext c = g.Open()) { c.BeginFigure(at(0, 1), true, true); for (int i = 1; i <= N; ++i) c.LineTo(at((double)i / N, 1), true, true); for (int i = N - 1; i > 0; --i) c.LineTo(at((double)i / N, -1), true, true); } g.Freeze(); return g;
		}
		Geometry Sea(double y, double a, double ph, double len) { StreamGeometry s = new StreamGeometry(); using (StreamGeometryContext c = s.Open()) { c.BeginFigure(new Point(0, H), true, true); for (double x = 0; x <= W; x += 5) c.LineTo(new Point(x, y + Math.Sin(x / len + ph) * a), false, false); c.LineTo(new Point(W, H), false, false); } s.Freeze(); return s; }
		void Step(double dt)
		{
			if (!IsVisible) return; t += Clock.Moves ? dt * (Full ? 1.25 : 1) : 0; level.To = Part; level.Step(dt); wave.Step(dt); flare.To = Full ? 1 : 0; flare.Step(dt); double v = Math.Max(0, Math.Min(1.05, level.X)), f = Math.Max(0, Math.Min(1.6, flare.X)), big = 0.2 + 0.55 * v + 0.35 * f;
			for (int i = 0; i < Tongues; ++i) { double pulse = 1 + 0.1 * Math.Sin(t * (2.3 + 0.3 * i) + i * 1.7); tongue[i].Data = Flame(Px[i], H - 1, Pw[i] * (0.75 + 0.3 * big), Ph[i] * big * pulse, 0.7 + 0.5 * f, i * 1.9); tongue[i].Opacity = Math.Min(1, 0.16 + 0.75 * v + 0.6 * f); } core.Data = Flame(85, H, 15, 62 * big + 8, 0.8, 0.5); core.Opacity = Math.Min(1, v + f) * 0.8;
			double y = H - v * (H + 3), a = v <= 0.001 ? 0 : 2 + Math.Min(9, Math.Abs(wave.X)); back.Data = Sea(y - 4, a, -t * 2.1 + 1.4, 9); front.Data = Sea(y, a, t * 2.8, 11); glow.Opacity = Math.Min(1, 0.06 + 0.45 * v + 0.45 * f) * (0.9 + 0.1 * Math.Sin(t * 2.3));
			for (int i = 0; i < Sparks; ++i) { age[i] += Clock.Moves ? dt * (0.24 + 0.02 * i) : 0; if (age[i] > 1) { age[i] = 0; sx[i] = 38 + rnd.NextDouble() * 94; } bool on = Clock.Moves && i < Sparks * Math.Min(1, 0.2 + v); spark[i].Opacity = on ? Math.Sin(Math.PI * age[i]) * 0.9 : 0; Canvas.SetLeft(spark[i], sx[i] + 7 * Math.Sin(t * 1.7 + i)); Canvas.SetTop(spark[i], H - 12 - age[i] * 146); }
		}
	}
}
