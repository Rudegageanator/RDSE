using System;
using System.Collections.Generic;
using System.IO;
using System.IO.Compression;
using System.Security.Cryptography;
using System.Text;

namespace DsPack
{

	static class Gf
	{
		static readonly byte[] Exp = new byte[512], Log = new byte[256];
		static Gf() { int x = 1; for (int i = 0; i < 255; ++i) { Exp[i] = (byte)x; Log[x] = (byte)i; int y = x << 1; if (y > 255) y ^= 0x11B; x = y ^ x; } for (int i = 255; i < 512; ++i) Exp[i] = Exp[i - 255]; }
		public static byte Mul(byte a, byte b) { return a == 0 || b == 0 ? (byte)0 : Exp[Log[a] + Log[b]]; }
		public static byte Div(byte a, byte b) { if (b == 0) throw new DivideByZeroException(); return a == 0 ? (byte)0 : Exp[Log[a] + 255 - Log[b]]; }
	}

	static class Shares
	{

		public static byte[][] Split(byte[] secret, int k, int n)
		{
			if (k < 1 || n > 255 || k > n) throw new ArgumentException("shares");
			byte[] c = new byte[secret.Length * (k - 1)]; using (RandomNumberGenerator r = RandomNumberGenerator.Create()) r.GetBytes(c);
			byte[][] o = new byte[n][];
			for (int s = 0; s < n; ++s)
			{
				o[s] = new byte[secret.Length]; byte x = (byte)(s + 1);
				for (int i = 0; i < secret.Length; ++i) { byte y = 0; for (int d = k - 2; d >= 0; --d) y = Gf.Mul((byte)(y ^ c[d * secret.Length + i]), x); o[s][i] = (byte)(y ^ secret[i]); }
			}
			return o;
		}
		public static byte[] Join(IList<KeyValuePair<int, byte[]>> p)
		{
			byte[] o = new byte[p[0].Value.Length];
			for (int a = 0; a < p.Count; ++a)
			{
				byte l = 1; for (int b = 0; b < p.Count; ++b) if (b != a) l = Gf.Mul(l, Gf.Div((byte)(p[b].Key + 1), (byte)((p[b].Key + 1) ^ (p[a].Key + 1))));
				for (int i = 0; i < o.Length; ++i) o[i] ^= Gf.Mul(p[a].Value[i], l);
			}
			return o;
		}
	}

	static class Sha
	{
		public static SHA256 New() { return new SHA256Cng(); }
		public static byte[] Of(params byte[][] parts) { using (SHA256 h = New()) { foreach (byte[] p in parts) h.TransformBlock(p, 0, p.Length, null, 0); h.TransformFinalBlock(new byte[0], 0, 0); return h.Hash; } }
		public static byte[] Text(string s, params byte[][] parts) { List<byte[]> l = new List<byte[]>(); l.Add(Encoding.ASCII.GetBytes(s)); l.AddRange(parts); return Of(l.ToArray()); }
		public static byte[] File(string path, Func<int, bool> more)
		{
			using (SHA256 h = New()) using (FileStream f = new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read, 1 << 16, FileOptions.SequentialScan))
			{
				byte[] b = new byte[1 << 20]; int n; while ((n = f.Read(b, 0, b.Length)) > 0) { h.TransformBlock(b, 0, n, null, 0); if (more != null && !more(n)) throw new OperationCanceledException(); }
				h.TransformFinalBlock(b, 0, 0); return h.Hash;
			}
		}
		public static bool Same(byte[] a, byte[] b) { if (a == null || b == null || a.Length != b.Length) return false; int d = 0; for (int i = 0; i < a.Length; ++i) d |= a[i] ^ b[i]; return d == 0; }
		public static string Hex(byte[] b) { StringBuilder s = new StringBuilder(); foreach (byte x in b) s.Append(x.ToString("x2")); return s.ToString(); }
	}

	class Proof { public string Path, Kind; public long Size; public byte[] Check, Share; }
	class Block { public int Part; public long At; public int Stored, Raw; public byte How; public byte[] Mac; }

	class Item { public string Path; public long At, Size, Time; }

	class Film { public string Path, Kind, To; public long Size; public byte[] Hash; }

	class Book
	{
		public const int BlockSize = 4 << 20; public const string Magic = "DsPack 1";
		public byte[] Salt, MasterCheck; public int Need; public List<Proof> Proofs = new List<Proof>();
		public string Title = "", Build = ""; public long Bytes, FilmBytes;
		public List<Block> Blocks = new List<Block>(); public List<Item> Items = new List<Item>(); public List<Film> Films = new List<Film>(); public Dictionary<string, string> Notes = new Dictionary<string, string>();
		byte[] table;

		public static byte[] Mask(byte[] fileHash, byte[] salt) { return Sha.Text("share", fileHash, salt); }
		public static byte[] CheckOf(byte[] fileHash) { return Sha.Text("check", fileHash); }

		public void Write(string path, Keys k)
		{
			MemoryStream m = new MemoryStream(); BinaryWriter w = new BinaryWriter(m, Encoding.UTF8);
			w.Write(Blocks.Count); foreach (Block b in Blocks) { w.Write((byte)b.Part); w.Write(b.At); w.Write(b.Stored); w.Write(b.Raw); w.Write(b.How); w.Write(b.Mac); }
			w.Write(Items.Count); foreach (Item i in Items) { w.Write(i.Path); w.Write(i.At); w.Write(i.Size); w.Write(i.Time); }
			w.Write(Films.Count); foreach (Film f in Films) { w.Write(f.Path); w.Write(f.Kind); w.Write(f.To); w.Write(f.Size); w.Write(f.Hash); }
			w.Write(Notes.Count); foreach (KeyValuePair<string, string> n in Notes) { w.Write(n.Key); w.Write(n.Value); }
			w.Flush(); byte[] raw = m.ToArray(); byte how; byte[] mac; byte[] c = Seal(raw, raw.Length, true, -1, k, out how, out mac);
			using (BinaryWriter o = new BinaryWriter(new FileStream(path, FileMode.Create), Encoding.UTF8))
			{
				o.Write(Encoding.ASCII.GetBytes(Magic)); o.Write(Title); o.Write(Build); o.Write(Bytes); o.Write(FilmBytes); o.Write(Salt); o.Write(MasterCheck); o.Write(Need);
				o.Write(Proofs.Count); foreach (Proof p in Proofs) { o.Write(p.Path); o.Write(p.Kind); o.Write(p.Size); o.Write(p.Check); o.Write(p.Share); }
				o.Write(raw.Length); o.Write(how); o.Write(mac); o.Write(c.Length); o.Write(c);
			}
		}
		int tableRaw; byte tableHow; byte[] tableMac;

		public static Book Read(string path)
		{
			Book b = new Book();
			using (BinaryReader r = new BinaryReader(new FileStream(path, FileMode.Open, FileAccess.Read, FileShare.Read), Encoding.UTF8))
			{
				if (Encoding.ASCII.GetString(r.ReadBytes(Magic.Length)) != Magic) throw new InvalidDataException("ds.idx is not a package table");
				b.Title = r.ReadString(); b.Build = r.ReadString(); b.Bytes = r.ReadInt64(); b.FilmBytes = r.ReadInt64(); b.Salt = r.ReadBytes(32); b.MasterCheck = r.ReadBytes(32); b.Need = r.ReadInt32();
				int n = r.ReadInt32(); for (int i = 0; i < n; ++i) { Proof p = new Proof(); p.Path = r.ReadString(); p.Kind = r.ReadString(); p.Size = r.ReadInt64(); p.Check = r.ReadBytes(32); p.Share = r.ReadBytes(32); b.Proofs.Add(p); }
				b.tableRaw = r.ReadInt32(); b.tableHow = r.ReadByte(); b.tableMac = r.ReadBytes(32); int l = r.ReadInt32(); b.table = r.ReadBytes(l); if (b.table.Length != l) throw new InvalidDataException("ds.idx is cut off");
			}
			return b;
		}

		public void Open(Keys k)
		{
			byte[] raw = Unseal(table, tableRaw, tableHow, tableMac, -1, k); BinaryReader r = new BinaryReader(new MemoryStream(raw), Encoding.UTF8);
			Blocks.Clear(); Items.Clear(); Films.Clear(); Notes.Clear();
			int n = r.ReadInt32(); for (int i = 0; i < n; ++i) { Block b = new Block(); b.Part = r.ReadByte(); b.At = r.ReadInt64(); b.Stored = r.ReadInt32(); b.Raw = r.ReadInt32(); b.How = r.ReadByte(); b.Mac = r.ReadBytes(32); Blocks.Add(b); }
			n = r.ReadInt32(); for (int i = 0; i < n; ++i) { Item t = new Item(); t.Path = r.ReadString(); t.At = r.ReadInt64(); t.Size = r.ReadInt64(); t.Time = r.ReadInt64(); Items.Add(t); }
			n = r.ReadInt32(); for (int i = 0; i < n; ++i) { Film f = new Film(); f.Path = r.ReadString(); f.Kind = r.ReadString(); f.To = r.ReadString(); f.Size = r.ReadInt64(); f.Hash = r.ReadBytes(32); Films.Add(f); }
			n = r.ReadInt32(); for (int i = 0; i < n; ++i) { string a = r.ReadString(); Notes[a] = r.ReadString(); }
		}

		static byte[] Filter(byte[] d, int n)
		{
			byte[] o = new byte[n]; int h = n / 2; int p0 = 0, p1 = 0;
			for (int i = 0; i < h; ++i) { int v = d[2 * i] | d[2 * i + 1] << 8; int e = v - p0; p0 = p1; p1 = v; o[i] = (byte)e; o[h + i] = (byte)(e >> 8); }
			if ((n & 1) != 0) o[n - 1] = d[n - 1]; return o;
		}
		static byte[] Unfilter(byte[] d, int n)
		{
			byte[] o = new byte[n]; int h = n / 2; int p0 = 0, p1 = 0;
			for (int i = 0; i < h; ++i) { int v = (d[i] | d[h + i] << 8) + p0 & 0xFFFF; p0 = p1; p1 = v; o[2 * i] = (byte)v; o[2 * i + 1] = (byte)(v >> 8); }
			if ((n & 1) != 0) o[n - 1] = d[n - 1]; return o;
		}
		static byte[] Deflate(byte[] d, int n) { MemoryStream m = new MemoryStream(n / 2); using (DeflateStream z = new DeflateStream(m, CompressionLevel.Optimal, true)) z.Write(d, 0, n); return m.ToArray(); }
		static byte[] Inflate(byte[] d, int n) { byte[] o = new byte[n]; using (DeflateStream z = new DeflateStream(new MemoryStream(d), CompressionMode.Decompress)) { int a = 0, k; while (a < n && (k = z.Read(o, a, n - a)) > 0) a += k; if (a != n) throw new InvalidDataException("block is cut off"); } return o; }

		static byte[] MacOf(byte[] c, int raw, byte how, long number, Keys k)
		{
			byte[] head = new byte[13]; BitConverter.GetBytes(number).CopyTo(head, 0); BitConverter.GetBytes(raw).CopyTo(head, 8); head[12] = how;
			return Sha.Of(k.MacOut, Sha.Of(k.MacIn, head, c));
		}
		static SymmetricAlgorithm Aes(long number, Keys k)
		{
			AesCng a = new AesCng(); a.KeySize = 256; a.Mode = CipherMode.CBC; a.Padding = PaddingMode.PKCS7; a.Key = k.Enc; byte[] iv = new byte[16]; Array.Copy(Sha.Of(k.Iv, BitConverter.GetBytes(number)), iv, 16); a.IV = iv; return a;
		}

		public static byte[] Seal(byte[] d, int n, bool pack, long number, Keys k, out byte how, out byte[] mac)
		{
			byte[] b = d; int l = n; how = 0;
			if (pack) { byte[] z = Deflate(d, n); if (z.Length < n * 0.98) { b = z; l = z.Length; how = 1; } byte[] y = Deflate(Filter(d, n), n); if (y.Length < l * 0.97) { b = y; l = y.Length; how = 2; } }
			byte[] c; using (SymmetricAlgorithm a = Aes(number, k)) using (ICryptoTransform t = a.CreateEncryptor()) c = t.TransformFinalBlock(b, 0, l);
			mac = MacOf(c, n, how, number, k); return c;
		}
		public static byte[] Unseal(byte[] c, int raw, byte how, byte[] mac, long number, Keys k)
		{
			if (!Sha.Same(mac, MacOf(c, raw, how, number, k))) throw new InvalidDataException("a part of the package is damaged (block " + number + "): copy the package again");
			byte[] b; using (SymmetricAlgorithm a = Aes(number, k)) using (ICryptoTransform t = a.CreateDecryptor()) b = t.TransformFinalBlock(c, 0, c.Length);
			if (how == 0) { if (b.Length != raw) throw new InvalidDataException("block length"); return b; }
			b = Inflate(b, raw); return how == 2 ? Unfilter(b, raw) : b;
		}
	}

	class Keys
	{
		public byte[] Enc, Iv, MacIn = new byte[64], MacOut = new byte[64];
		public Keys(byte[] master)
		{
			Enc = Sha.Text("enc", master); Iv = Sha.Text("iv", master); byte[] m = Sha.Text("mac", master); for (int i = 0; i < 64; ++i) { byte x = i < m.Length ? m[i] : (byte)0; MacIn[i] = (byte)(x ^ 0x36); MacOut[i] = (byte)(x ^ 0x5C); }
		}
	}

	class Game
	{
		public string Root; public bool Sorted;
		public static readonly string[] Parts = { "characters", "collision", "cp11demonssouls", "eboot.bin", "globalillumination", "levels", "materials", "movies", "particles", "props", "scripts", "sound", "textures" };
		public List<string> Missing()
		{
			List<string> l = new List<string>(); if (Sorted) return l;
			foreach (string s in Parts) { string p = Path.Combine(Root, s); if (!Directory.Exists(p) && !File.Exists(p)) l.Add(s); }
			return l;
		}
		public bool Shut()
		{
			try
			{
				using (FileStream f = File.OpenRead(Path.Combine(Root, "eboot.bin"))) using (BinaryReader r = new BinaryReader(f))
				{
					if (r.ReadUInt32() == 0x464C457F) return false; f.Position = 0x18; int n = r.ReadUInt16(); f.Position = 0x20;
					for (int i = 0; i < n; ++i) { ulong a = r.ReadUInt64(); f.Position += 24; if ((a & 0x800) != 0 && (a & 10) != 0) return true; }
					return r.ReadUInt32() != 0x464C457F;
				}
			}
			catch (Exception) { return false; }
		}
		public string At(string kind, string path) { return Path.Combine(Root, ((Sorted ? kind + "/" : "") + path).Replace('/', '\\')); }
		static Game Try(string f)
		{
			try
			{
				if (File.Exists(Path.Combine(f, "movies\\main_menu.bk2")) || Directory.Exists(Path.Combine(f, "levels")) && Directory.Exists(Path.Combine(f, "scripts\\worlds"))) return new Game { Root = f };
				if (File.Exists(Path.Combine(f, "videos\\movies\\main_menu.bk2"))) return new Game { Root = f, Sorted = true };
			}
			catch (Exception) { }
			return null;
		}

		public static Game Find(string f)
		{
			if (string.IsNullOrWhiteSpace(f)) return null;
			try { f = Path.GetFullPath(f.Trim().Trim('"')); if (!Directory.Exists(f)) return null; } catch (Exception) { return null; }
			Game g = Try(f); if (g != null) return g; string up = Path.GetDirectoryName(f);
			foreach (string d in Below(f)) if ((g = Try(d)) != null) return g;
			if (Path.GetPathRoot(f) != f) foreach (string d in Below(f)) foreach (string e in Below(d)) if ((g = Try(e)) != null) return g;

			for (int i = 0; i < 2 && up != null; ++i, up = Path.GetDirectoryName(up)) if ((g = Try(up)) != null) return g;
			return null;
		}
		static IEnumerable<string> Below(string f) { string[] d; try { d = Directory.GetDirectories(f); } catch (Exception) { return new string[0]; } return d.Length > 400 ? new string[0] : d; }

		public int Check(Book b, List<KeyValuePair<int, byte[]>> good, Func<int, int, bool> step)
		{
			int missing = 0;
			for (int i = 0; i < b.Proofs.Count; ++i)
			{
				Proof p = b.Proofs[i]; string f = At(p.Kind, p.Path);
				if (step != null && !step(i, b.Proofs.Count)) throw new OperationCanceledException();
				FileInfo n = new FileInfo(f); if (!n.Exists) { ++missing; continue; }
				if (n.Length != p.Size) continue;
				byte[] h; try { h = Sha.File(f, null); } catch (IOException) { continue; } catch (UnauthorizedAccessException) { continue; }
				if (!Sha.Same(Book.CheckOf(h), p.Check)) continue;
				byte[] s = Book.Mask(h, b.Salt); for (int j = 0; j < s.Length; ++j) s[j] ^= p.Share[j]; good.Add(new KeyValuePair<int, byte[]>(i, s));
			}
			return missing;
		}
		public static Keys Key(Book b, List<KeyValuePair<int, byte[]>> good)
		{
			if (b.Need == 0) { byte[] o = Sha.Text("open", b.Salt); return Sha.Same(Sha.Text("master", o), b.MasterCheck) ? new Keys(o) : null; }
			if (good.Count < b.Need) return null;
			byte[] m = Shares.Join(good.GetRange(0, b.Need)); return Sha.Same(Sha.Text("master", m), b.MasterCheck) ? new Keys(m) : null;
		}
	}
}
