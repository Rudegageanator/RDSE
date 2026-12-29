using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Text;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Runtime.InteropServices.ComTypes;
using System.Security.Cryptography;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

[assembly: AssemblyTitle("Install Demons Souls in Unreal")]
[assembly: AssemblyDescription("For your own computers only")]
[assembly: AssemblyVersion("1.0.0.0")]

namespace DsPack
{

	class Plain : Exception { public Plain(string s) : base(s) { } }

	class Work
	{
		public const string Name = "Demons Souls in Unreal", List = "installed files.txt"; public const int LongestFolder = 150;   public string Data, To; public Book Book; public Keys Keys; public Game Game; public int Quality; public bool Shortcut = true, StartMenu, Runtime = true; public int Width = 1920, Height = 1080;
		public volatile bool Stop; public long Done, Total; public volatile string Say = ""; public volatile int StepNo, StepAll; public long ConvFrom; public DateTime ConvAt; public readonly System.Collections.Concurrent.ConcurrentQueue<string> Ended = new System.Collections.Concurrent.ConcurrentQueue<string>(); public string RuntimeNote = ""; public readonly List<string> FilmNotes = new List<string>(); readonly List<string> made = new List<string>(); readonly HashSet<string> had = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
		public string Exe { get { return Path.Combine(To, Name + ".exe"); } }

		public static string Gb(long b) { return (b / 1073741824.0).ToString(b < 10L << 30 ? "0.0" : "0") + " GB"; }
		public static long Free(string f) { try { return new DriveInfo(Path.GetPathRoot(Path.GetFullPath(f))).AvailableFreeSpace; } catch (Exception) { return -1; } }
		public static bool Installed(string f) { return File.Exists(Path.Combine(f, List)); }
		static string In(string to, string rel) { string p = Path.GetFullPath(Path.Combine(to, rel.Replace('/', '\\'))); if (!p.StartsWith(Path.GetFullPath(to).TrimEnd('\\') + "\\", StringComparison.OrdinalIgnoreCase)) throw new InvalidDataException("bad path in the package: " + rel); return p; }

		public void Whole()
		{
			Dictionary<int, long> need = new Dictionary<int, long>(); foreach (Block b in Book.Blocks) { long e = b.At + b.Stored, o; if (!need.TryGetValue(b.Part, out o) || e > o) need[b.Part] = e; }
			foreach (KeyValuePair<int, long> p in need) { FileInfo f = new FileInfo(PartFile(p.Key)); if (!f.Exists || f.Length < p.Value) throw new Plain("The file " + f.Name + " in the folder \"data\" is " + (f.Exists ? "not complete" : "missing") + ". Copy the whole folder again."); }
		}
		string PartFile(int n) { return Path.Combine(Data, string.Format("ds_{0:00}.bin", n)); }
		void Check() { if (Stop) throw new OperationCanceledException(); }

		public void Run()
		{
			Whole(); To = Path.GetFullPath(To); if (To.Length > LongestFolder) throw new Plain("The name of the folder " + To + " is too long for Windows. Choose a shorter one."); Total = Math.Max(1, Book.Bytes + Book.FilmBytes + (Converts ? Weight : 0)); long needs = Need(Book); bool fresh = !Installed(To);
			try { Directory.CreateDirectory(To); string t = Path.Combine(To, "write test.tmp"); File.WriteAllText(t, ""); File.Delete(t); }
			catch (Exception e) { throw new Plain("Nothing can be written to " + To + " (" + e.Message.Trim() + "). Choose another folder, for example C:\\Games\\" + Name + "."); }
			long free = Free(To); if (fresh && free >= 0 && free < needs + (2L << 30)) throw new Plain("Not enough space: " + Gb(needs) + " are needed and " + Gb(free) + " are free.");
			if (!fresh) foreach (string s in File.ReadAllLines(Path.Combine(To, List))) if (s.Length > 0) had.Add(s);
			if (!fresh && free >= 0) { long old = 0; foreach (string s in had) try { FileInfo i = new FileInfo(In(To, s)); if (i.Exists) old += i.Length; } catch (Exception) { } if (free + old < needs + (2L << 30)) throw new Plain("Not enough space for the newer copy: " + Gb(needs) + " are needed, " + Gb(free + old) + " are there with the older copy taken away."); }
			try
			{
				Unpack(); Films(); if (Converts) Convert(); Say = "Finishing";

				HashSet<string> now = new HashSet<string>(StringComparer.OrdinalIgnoreCase); foreach (Item i in Book.Items) now.Add(i.Path); foreach (Film f in Book.Films) now.Add(f.To);
				foreach (string s in had) if (!now.Contains(s)) try { File.Delete(In(To, s)); } catch (Exception) { }
				List<string> l = new List<string>(now); l.Sort(StringComparer.OrdinalIgnoreCase); File.WriteAllLines(Path.Combine(To, List), l);
			}
			catch (Exception) { if (fresh) Undo(); else Half = made.Count > 0; throw; }
			Settings(); string IconTo = Exe;
#if CLEAN
			IconTo = Path.Combine(To, "Launcher.exe");
#endif
			if (Shortcut) Link(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory), Name + ".lnk"), "", IconTo); if (StartMenu) Link(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Programs), Name + ".lnk"), "", IconTo); Link(Path.Combine(To, "Start with a log.lnk"), "log"); if (Runtime) Prerequisites();
			try { File.WriteAllText(Path.Combine(To, "version.txt"), Book.Build); } catch (Exception) { }
#if CLEAN
			try { string self = System.Windows.Forms.Application.ExecutablePath, launcher = Path.Combine(To, "Launcher.exe"); if (!string.Equals(self, launcher, StringComparison.OrdinalIgnoreCase)) { File.Copy(self, launcher, true); made.Add(launcher); File.Copy(Path.Combine(Path.GetDirectoryName(self), "data", "ds.idx"), Path.Combine(To, "ds.idx"), true); made.Add(Path.Combine(To, "ds.idx")); } } catch (Exception) { }
#endif
			DsHome.Remember(To, Book.Build); Done = Total; Say = "Ready";
		}

		public bool Half;
		void Undo()
		{
			Say = "Taking back what was written"; foreach (string f in made) try { File.Delete(f); } catch (Exception) { }
			HashSet<string> dirs = new HashSet<string>(StringComparer.OrdinalIgnoreCase); foreach (string f in made) for (string d = Path.GetDirectoryName(f); d != null && d.Length >= To.Length; d = Path.GetDirectoryName(d)) dirs.Add(d);
			List<string> l = new List<string>(dirs); l.Sort((a, b) => b.Length - a.Length); foreach (string d in l) try { Directory.Delete(d, false); } catch (Exception) { }
		}

		FileStream Create(string rel, long size)
		{
			string p = In(To, rel); Directory.CreateDirectory(Path.GetDirectoryName(p));
			try { if (File.Exists(p)) File.SetAttributes(p, FileAttributes.Normal); FileStream f = new FileStream(p, FileMode.Create, FileAccess.Write, FileShare.None, 1 << 16); made.Add(p); if (size > 1 << 24) f.SetLength(size); return f; }
			catch (IOException e) { throw new Plain("The file " + p + " cannot be written (" + e.Message.Trim() + "). If the game is running, close it first."); }
		}

		void Unpack()
		{
			Say = "Unpacking the game"; Queue<Task<byte[]>> q = new Queue<Task<byte[]>>(); object gate = new object(); int most = Math.Max(4, Environment.ProcessorCount * 2); Exception bad = null; bool leave = false;
			Thread rd = new Thread(delegate()
			{
				FileStream f = null; int part = -1;
				try
				{
					for (int i = 0; i < Book.Blocks.Count; ++i)
					{
						Block b = Book.Blocks[i]; if (b.Part != part) { if (f != null) f.Dispose(); part = b.Part; f = new FileStream(PartFile(part), FileMode.Open, FileAccess.Read, FileShare.Read, 1 << 20, FileOptions.SequentialScan); }
						if (f.Position != b.At) f.Position = b.At; byte[] c = new byte[b.Stored]; int a = 0, r; while (a < c.Length && (r = f.Read(c, a, c.Length - a)) > 0) a += r; if (a != c.Length) throw new Plain("The file " + Path.GetFileName(PartFile(part)) + " is not complete. Copy the whole folder again.");
						int num = i; Task<byte[]> t = Task.Run(() => Book.Unseal(c, b.Raw, b.How, b.Mac, num, Keys));
						lock (gate) { while (q.Count >= most && !leave) Monitor.Wait(gate); if (leave) return; q.Enqueue(t); Monitor.PulseAll(gate); }
					}
				}
				catch (Exception e) { lock (gate) { bad = e; Monitor.PulseAll(gate); } }
				finally { if (f != null) f.Dispose(); }
			});
			rd.IsBackground = true; rd.Start(); int n = 0; FileStream o = null; long pos = 0;
			try
			{
				for (int i = 0; i < Book.Blocks.Count; ++i)
				{
					Check(); Task<byte[]> t; lock (gate) { while (q.Count == 0 && bad == null) Monitor.Wait(gate); if (q.Count == 0) throw bad; t = q.Dequeue(); Monitor.PulseAll(gate); }
					byte[] d; try { d = t.Result; } catch (AggregateException e) { throw e.InnerException; }
					long end = pos + d.Length; long at = pos;
					while (n < Book.Items.Count)
					{
						Item it = Book.Items[n]; if (o == null) { if (it.At >= end && it.Size > 0) break; o = Create(it.Path, it.Size); }
						long from = Math.Max(at, it.At), to = Math.Min(end, it.At + it.Size); if (to > from) { o.Write(d, (int)(from - pos), (int)(to - from)); at = to; Done += to - from; }
						if (it.At + it.Size > end) break;
						string p = o.Name; o.Dispose(); o = null; try { File.SetLastWriteTimeUtc(p, DateTime.FromFileTimeUtc(it.Time)); } catch (Exception) { } ++n;
					}
					pos = end;
				}
			}
			finally { if (o != null) o.Dispose(); lock (gate) { leave = true; Monitor.PulseAll(gate); } }
			if (n != Book.Items.Count) throw new InvalidDataException("the package ends too early");
		}

		void Films()
		{
			Say = "Copying the films out of your game files"; byte[] b = new byte[4 << 20];
			foreach (Film f in Book.Films)
			{
				string s = Game.At(f.Kind, f.Path); FileInfo i = new FileInfo(s); if (!i.Exists) { FilmNotes.Add("missing: " + s); Done += f.Size; continue; }
				FileInfo old = new FileInfo(In(To, f.To)); bool same = old.Exists && old.Length == f.Size && had.Contains(f.To); if (same) { Done += f.Size; continue; }
				using (SHA256 h = Sha.New()) using (FileStream r = new FileStream(s, FileMode.Open, FileAccess.Read, FileShare.Read, 1 << 20, FileOptions.SequentialScan)) using (FileStream w = Create(f.To, i.Length))
				{
					int n; while ((n = r.Read(b, 0, b.Length)) > 0) { Check(); w.Write(b, 0, n); h.TransformBlock(b, 0, n, null, 0); Done += n; } h.TransformFinalBlock(b, 0, 0);
					if (!Sha.Same(h.Hash, f.Hash)) FilmNotes.Add("not the same as on the first computer: " + s);
				}
			}
		}

		const string Tool = "Converter/DsConvert.exe"; public const long Weight = 12L << 30;   public const long Room = 100L * 1000 * 1000 * 1000;
		public bool Converts { get { foreach (Item i in Book.Items) if (string.Equals(i.Path.Replace('\\', '/'), Tool, StringComparison.OrdinalIgnoreCase)) return true; return false; } }

		public static long Need(Book b)
		{
#if CLEAN
			return b.Bytes + b.FilmBytes + Room;
#else
			return b.Bytes + b.FilmBytes;
#endif
		}
		public static string Made(string to) { return Path.Combine(to, "NexusUE\\Content\\Clean"); }

		public static bool Small(string to)
		{
			try
			{
				string adds = Path.Combine(to, "Converter\\data_adds.txt"), have = Path.Combine(to, "NexusUE\\Content\\Ds\\Data\\made_by.txt"); if (!File.Exists(adds) || !File.Exists(have)) return false;
				string made = File.ReadAllText(have).Trim(); foreach (string l in File.ReadAllLines(adds)) if (l.Trim() != "" && made == l.Trim()) return true; return false;
			}
			catch (Exception) { return false; }
		}

		static readonly string[] Spoken = { "de", "German", "es", "Spanish", "fr", "French", "it", "Italian", "br", "Portuguese (Brazil)", "jp", "Japanese", "la", "Spanish (Latin America)" };
		public static string Voices(string to)
		{
			try
			{
				string f = Path.Combine(to, "NexusUE\\Saved\\voices_wanted.txt"); if (!File.Exists(f)) return ""; string v = File.ReadAllText(f).Trim(); int i = Array.IndexOf(Spoken, v); if (i < 0 || i % 2 != 0 || !Directory.Exists(Path.Combine(to, "NexusUE\\Content\\Ds\\voice"))) return "";
				return File.Exists(Path.Combine(to, "NexusUE\\Content\\Ds\\voice\\" + v + "\\made.txt")) ? "" : Spoken[i + 1];
			}
			catch (Exception) { return ""; }
		}
		public static bool Unmade(string to)
		{
			try
			{
				string want = Path.Combine(to, "Converter\\data_version.txt"), have = Path.Combine(to, "NexusUE\\Content\\Ds\\Data\\made_by.txt"); if (!File.Exists(want)) return false;
				return !File.Exists(have) || !File.ReadAllText(have).Trim().StartsWith(File.ReadAllText(want).Trim(), StringComparison.Ordinal) || !File.Exists(Path.Combine(Made(to), "Things.dsr"));
			}
			catch (Exception) { return false; }
		}
		void Convert()
		{
			if (Game.Sorted) throw new Plain("Choose the untouched folder of the game (with \"characters\", \"levels\", \"scripts\" and so on side by side): the converter needs it as it came."); string exe = In(To, Tool), dir = Made(To), last = ""; long from = Done; ConvFrom = from; ConvAt = DateTime.Now; bool told = false; Say = "Converting: Reading the game folder"; Directory.CreateDirectory(dir);
			ProcessStartInfo s = new ProcessStartInfo(exe, "-m ds_convert \"" + Game.Root.TrimEnd('\\') + "\" \"" + dir + "\"") { UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, WorkingDirectory = Path.GetDirectoryName(exe), StandardOutputEncoding = System.Text.Encoding.UTF8 };
			using (Process p = Process.Start(s))
			{
				string l;
				bool over = false; Thread guard = new Thread(delegate() { while (!Volatile.Read(ref over)) { if (Stop) { try { foreach (Process k in Children(p.Id)) k.Kill(); p.Kill(); } catch (Exception) { } return; } Thread.Sleep(150); } }); guard.IsBackground = true; guard.Start();
				while ((l = p.StandardOutput.ReadLine()) != null)
				{
					if (l.StartsWith("P ")) { string[] q = l.Split(new char[] { ' ' }, 3); double v; if (q.Length > 2 && double.TryParse(q[1], System.Globalization.NumberStyles.Float, System.Globalization.CultureInfo.InvariantCulture, out v)) { Done = from + (long)(Weight * Math.Max(0, Math.Min(1, v))); if (v >= 0.97) Say = "Converting: Preparing the launcher"; else { if (!told) Say = "Converting: " + q[2]; if (v > 0) Ended.Enqueue(q[2]); } } }
					else if (l.StartsWith("NOW ")) { string[] q = l.Split(new char[] { ' ' }, 4); int i, k; if (q.Length > 3 && int.TryParse(q[1], out i) && int.TryParse(q[2], out k)) { told = true; StepNo = Math.Max(StepNo, i); StepAll = k; Say = "Converting: " + q[3]; } }
					else if (l.StartsWith("FAILED")) last = l.Substring(6).Trim();
				}
				p.WaitForExit(); Volatile.Write(ref over, true); guard.Join(1000); foreach (string f in Directory.GetFiles(dir)) made.Add(f); Check(); if (p.ExitCode != 0) throw new Plain("The game files could not be converted" + (last == "" ? "." : ": " + last)); Done = from + Weight;
			}
		}
		  List<Process> Children(int id) { List<Process> l = new List<Process>(); foreach (Process p in Process.GetProcessesByName("ds_pictures")) try { if (p.MainModule.FileName.StartsWith(Path.GetFullPath(To), StringComparison.OrdinalIgnoreCase)) l.Add(p); } catch (Exception) { } return l; }

		void Settings()
		{
			string p = Path.Combine(To, "NexusUE\\Saved\\Config\\Windows\\GameUserSettings.ini"); if (File.Exists(p)) return;
			Directory.CreateDirectory(Path.GetDirectoryName(p)); File.WriteAllText(p, DsPack.Quality.Ini(Quality, Width, Height));
		}

		void Prerequisites()
		{
			string r = Path.Combine(To, "Engine\\Extras\\Redist\\en-us\\vc_redist.x64.exe"); if (!File.Exists(r)) { RuntimeNote = "the package has no Visual C++ runtime"; return; }
			Version have = Machine.Runtime(); FileVersionInfo v = FileVersionInfo.GetVersionInfo(r); Version want = new Version(v.FileMajorPart, v.FileMinorPart, v.FileBuildPart); if (have != null && have >= want) { RuntimeNote = "Visual C++ runtime " + have + " is there"; return; }
			Say = "Installing the Visual C++ runtime (Windows asks for permission)";
			try
			{
				ProcessStartInfo s = new ProcessStartInfo(r, "/install /quiet /norestart") { UseShellExecute = true, Verb = "runas" };
				using (Process p = Process.Start(s)) { p.WaitForExit(); RuntimeNote = "Visual C++ runtime: result " + p.ExitCode; if (p.ExitCode != 0 && p.ExitCode != 1638 && p.ExitCode != 3010 && Machine.Runtime() == null) RuntimeNote = "!The Visual C++ runtime could not be installed (result " + p.ExitCode + "). Start this file yourself: " + r; }
			}
			catch (Exception e) { RuntimeNote = "!The Visual C++ runtime was not installed (" + e.Message.Trim() + "). Start this file yourself: " + r; }
		}

		[ComImport, Guid("00021401-0000-0000-C000-000000000046")] class ShellLink { }
		[ComImport, InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("000214F9-0000-0000-C000-000000000046")]
		interface IShellLinkW
		{
			void GetPath(IntPtr f, int n, IntPtr d, uint fl); void GetIDList(out IntPtr p); void SetIDList(IntPtr p); void GetDescription(IntPtr s, int n); void SetDescription([MarshalAs(UnmanagedType.LPWStr)] string s);
			void GetWorkingDirectory(IntPtr s, int n); void SetWorkingDirectory([MarshalAs(UnmanagedType.LPWStr)] string s); void GetArguments(IntPtr s, int n); void SetArguments([MarshalAs(UnmanagedType.LPWStr)] string s);
			void GetHotkey(out short k); void SetHotkey(short k); void GetShowCmd(out int c); void SetShowCmd(int c); void GetIconLocation(IntPtr s, int n, out int i); void SetIconLocation([MarshalAs(UnmanagedType.LPWStr)] string s, int i);
			void SetRelativePath([MarshalAs(UnmanagedType.LPWStr)] string s, uint r); void Resolve(IntPtr h, uint f); void SetPath([MarshalAs(UnmanagedType.LPWStr)] string s);
		}

		void Link(string file, string words, string target = null)
		{
			try
			{
				IShellLinkW l = (IShellLinkW)new ShellLink(); l.SetPath(target ?? Exe); l.SetArguments(words); l.SetWorkingDirectory(To); l.SetDescription(Name); l.SetIconLocation(target ?? Exe, 0);
				((IPersistFile)l).Save(file, true);
			}
			catch (Exception) { }
		}
	}

	static class Pick
	{
		[ComImport, Guid("DC1C5A9C-E88A-4DDE-A5A1-60F82A20AEF7")] class Dialog { }
		[ComImport, InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("42F85136-DB7E-439C-85F1-E4075D135FC8")]
		interface IFileDialog
		{
			[PreserveSig] int Show(IntPtr h); void SetFileTypes(uint n, IntPtr p); void SetFileTypeIndex(uint i); void GetFileTypeIndex(out uint i); void Advise(IntPtr p, out uint c); void Unadvise(uint c); void SetOptions(uint o); void GetOptions(out uint o);
			void SetDefaultFolder(IShellItem i); void SetFolder(IShellItem i); void GetFolder(out IShellItem i); void GetCurrentSelection(out IShellItem i); void SetFileName([MarshalAs(UnmanagedType.LPWStr)] string s); void GetFileName([MarshalAs(UnmanagedType.LPWStr)] out string s);
			void SetTitle([MarshalAs(UnmanagedType.LPWStr)] string s); void SetOkButtonLabel([MarshalAs(UnmanagedType.LPWStr)] string s); void SetFileNameLabel([MarshalAs(UnmanagedType.LPWStr)] string s); void GetResult(out IShellItem i);
		}
		[ComImport, InterfaceType(ComInterfaceType.InterfaceIsIUnknown), Guid("43826D1E-E718-42EE-BC55-A1E261C37BFE")]
		interface IShellItem { void BindToHandler(IntPtr b, ref Guid h, ref Guid r, out IntPtr p); void GetParent(out IShellItem i); void GetDisplayName(uint n, [MarshalAs(UnmanagedType.LPWStr)] out string s); }
		[DllImport("shell32.dll", CharSet = CharSet.Unicode, PreserveSig = false)] static extern void SHCreateItemFromParsingName(string p, IntPtr b, ref Guid r, out IShellItem i);
		public static string Folder(IWin32Window w, string title, string at)
		{
			try
			{
				IFileDialog d = (IFileDialog)new Dialog(); uint o; d.GetOptions(out o); d.SetOptions(o | 0x20 | 0x40 | 0x8); d.SetTitle(title);
				while (!string.IsNullOrEmpty(at) && !Directory.Exists(at)) at = Path.GetDirectoryName(at);
				if (!string.IsNullOrEmpty(at)) { Guid g = typeof(IShellItem).GUID; IShellItem i; SHCreateItemFromParsingName(at, IntPtr.Zero, ref g, out i); d.SetFolder(i); }
				if (d.Show(w.Handle) != 0) return null; IShellItem r; d.GetResult(out r); string s; r.GetDisplayName(0x80058000, out s); return s;
			}
			catch (Exception) { using (FolderBrowserDialog f = new FolderBrowserDialog()) { f.Description = title; return f.ShowDialog(w) == DialogResult.OK ? f.SelectedPath : null; } }
		}
	}

	static class Ask
	{

		public static int Good;

		public static string Judge(string f, Book b, out Game g, out Keys k, Func<int, int, bool> step)
		{
			k = null; g = Game.Find(f);
			if (g == null) return !Directory.Exists(f.Trim().Trim('"')) ? "This folder does not exist." : "The game is not in this folder. Choose the folder with \"characters\", \"levels\" and \"scripts\" in it. The files must lie there openly, not inside a .pkg or an archive.";
			List<KeyValuePair<int, byte[]>> good = new List<KeyValuePair<int, byte[]>>(); if (b.Proofs.Count > 0) g.Check(b, good, step); k = Game.Key(b, good);
			if (k == null) return "This installer is damaged. Please download it again.";
			b.Open(k); List<string> no = g.Missing(); Good = Game.Parts.Length - no.Count; if (no.Count > 0) return "Not found in this folder: " + string.Join(", ", no.ToArray()) + ". Parts of the game may be missing.";
			return g.Shut() ? "The file eboot.bin in this folder is still encrypted and cannot be read. Many parts of the game would be missing." : "";
		}
	}

	static class Start
	{
		static string Arg(string[] a, string n) { foreach (string s in a) if (s.StartsWith("/" + n + "=", StringComparison.OrdinalIgnoreCase)) return s.Substring(n.Length + 2).Trim('"'); return null; }
		static bool Has(string[] a, string n) { foreach (string s in a) if (string.Equals(s, "/" + n, StringComparison.OrdinalIgnoreCase)) return true; return false; }

		[STAThread]
		static int Main(string[] a)
		{
			if (Arg(a, "prepare") != null) return Rights.Prepare(Arg(a, "prepare"), Arg(a, "for") ?? ""); string here = Path.GetDirectoryName(Application.ExecutablePath), data = Arg(a, "data") ?? Path.Combine(here, "data"); Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false); Book b;
			try { b = Book.Read(Path.Combine(data, "ds.idx")); }
			catch (Exception e)
			{
#if CLEAN
				string found = DsHome.Find(); if (found != null && !Has(a, "quiet") && Arg(a, "shots") == null) { Launcher w0 = new Launcher(found, null, data); string ls0 = Arg(a, "launchshot"); if (ls0 != null) { w0.Shot = ls0; w0.Snap(); return 0; } new System.Windows.Application { ShutdownMode = System.Windows.ShutdownMode.OnMainWindowClose }.Run(w0); return 0; }
#endif
				string s = "The folder \"data\" must lie beside this program. Copy the whole folder \"" + Work.Name + "\", not only the program.\n\n(" + e.Message + ")"; if (Has(a, "quiet")) { Log(a, s); return 1; }
				MessageBox.Show(s, "Install " + Work.Name, MessageBoxButtons.OK, MessageBoxIcon.Warning); return 1;
			}
#if CLEAN
			{
				string found = DsHome.Find();
				if (found != null && !Has(a, "quiet") && Arg(a, "shots") == null && Arg(a, "game") == null && Arg(a, "to") == null && !Has(a, "setup"))
				{ Launcher w0 = new Launcher(found, b, data); string ls2 = Arg(a, "launchshot"); if (ls2 != null) { w0.Shot = ls2; w0.Snap(); return 0; } new System.Windows.Application { ShutdownMode = System.Windows.ShutdownMode.OnMainWindowClose }.Run(w0); return 0; }
			}
#endif
			if (Has(a, "quiet")) return Quiet(a, b, data); if (Arg(a, "shots") != null) AppDomain.CurrentDomain.UnhandledException += delegate(object o, UnhandledExceptionEventArgs e) { Directory.CreateDirectory(Arg(a, "shots")); File.WriteAllText(Path.Combine(Arg(a, "shots"), "error.txt"), e.ExceptionObject.ToString()); Environment.Exit(9); };
			Face w = new Face(b, data); string shots = Arg(a, "shots"); if (shots != null) { if (Arg(a, "stopat") != null) w.StopAt = double.Parse(Arg(a, "stopat"), System.Globalization.CultureInfo.InvariantCulture); w.Shots(shots, Arg(a, "game"), Arg(a, "to"), Has(a, "really")); return 0; }
			w.Folders(Arg(a, "game"), Arg(a, "to")); w.Loaded += delegate { if (Arg(a, "game") == null) w.Search(); }; new System.Windows.Application { ShutdownMode = System.Windows.ShutdownMode.OnMainWindowClose }.Run(w); return 0;
		}
		static void Log(string[] a, string s) { string f = Arg(a, "log"); if (f != null) File.AppendAllText(f, DateTime.Now.ToString("HH:mm:ss ") + s + "\r\n"); }
		static int Quiet(string[] a, Book b, string data)
		{
			try
			{
				Game g; Keys k; string s = Ask.Judge(Arg(a, "game") ?? "", b, out g, out k, null); Log(a, s); if (k == null) return 3; Machine.Look(); int q = Arg(a, "quality") != null ? int.Parse(Arg(a, "quality")) : Quality.For(Machine.CardGb);
				Rectangle r = Screen.PrimaryScreen.Bounds; Work w = new Work { Data = data, Book = b, Keys = k, Game = g, To = Arg(a, "to"), Quality = q, Shortcut = !Has(a, "noshortcut"), Runtime = !Has(a, "noruntime"), Width = r.Width, Height = r.Height };
				Log(a, string.Format("card {0} {1:0.0} GB, quality {2}, screen {3}x{4}, to {5}", Machine.Card, Machine.CardGb, q, r.Width, r.Height, w.To)); Stopwatch t = Stopwatch.StartNew(); string last = "";
				using (System.Threading.Timer m = new System.Threading.Timer(delegate { string n = w.Say; if (n != last) { last = n; Log(a, n + " (" + Work.Gb(w.Done) + " of " + Work.Gb(w.Total) + ")"); } }, null, 100, 100)) { Rights.Ensure(w.To); w.Run(); } foreach (string n in w.FilmNotes) Log(a, "film " + n);
				Log(a, string.Format("installed in {0:0} s: {1}; {2}", t.Elapsed.TotalSeconds, Work.Gb(w.Total), w.RuntimeNote)); return 0;
			}
			catch (Exception e) { Log(a, "FAILED " + (e is Plain ? e.Message : e.ToString())); return 1; }
		}
	}
}
