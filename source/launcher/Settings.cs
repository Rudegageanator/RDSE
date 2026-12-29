using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Text;
using Microsoft.Win32;

namespace DsPack
{
	static class Machine
	{
		public static string Card = ""; public static double CardGb;

		public static void Look()
		{
			try
			{
				using (RegistryKey c = Registry.LocalMachine.OpenSubKey(@"SYSTEM\CurrentControlSet\Control\Class\{4d36e968-e325-11ce-bfc1-08002be10318}"))
					if (c != null) foreach (string n in c.GetSubKeyNames())
					{
						try
						{
							using (RegistryKey k = c.OpenSubKey(n))
							{
								object q = k == null ? null : k.GetValue("HardwareInformation.qwMemorySize"); double gb = 0;
								if (q is long) gb = (long)q / 1073741824.0; else { object m = k == null ? null : k.GetValue("HardwareInformation.MemorySize"); if (m is int) gb = (uint)(int)m / 1073741824.0; else if (m is byte[] && ((byte[])m).Length >= 4) gb = BitConverter.ToUInt32((byte[])m, 0) / 1073741824.0; }
								if (gb > CardGb) { CardGb = gb; Card = (k.GetValue("DriverDesc") as string) ?? ""; }
							}
						}
						catch (Exception) { }
					}
			}
			catch (Exception) { }
		}

		public static Version Runtime()
		{
			try
			{
				using (RegistryKey b = RegistryKey.OpenBaseKey(RegistryHive.LocalMachine, RegistryView.Registry64)) using (RegistryKey k = b.OpenSubKey(@"SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\X64"))
					if (k != null && Convert.ToInt32(k.GetValue("Installed", 0)) == 1) return new Version(Convert.ToInt32(k.GetValue("Major", 0)), Convert.ToInt32(k.GetValue("Minor", 0)), Convert.ToInt32(k.GetValue("Bld", 0)));
			}
			catch (Exception) { }
			return null;
		}
	}

	static class Quality
	{
		public static readonly string[] Names = { "Full: as on the first computer (graphics card with 12 GB)", "High (graphics card with 8 GB)", "Medium (graphics card with 6 GB)", "Low (graphics card with 4 GB)", "Very low (less than 4 GB, or graphics built into the processor)" };
		public static int For(double gb) { return gb >= 10.5 ? 0 : gb >= 7 ? 1 : gb >= 5.5 ? 2 : gb >= 3.5 ? 3 : 4; }

		public static string Ini(int q, int w, int h)
		{
			int t = q == 0 ? 3 : q == 1 ? 2 : q == 4 ? 0 : 1, s = q == 0 ? 3 : q <= 2 ? 2 : 4 - q, e = q <= 1 ? 3 : 4 - q; StringBuilder b = new StringBuilder();
			b.Append("[/Script/Engine.GameUserSettings]\r\nbUseVSync=False\r\nbUseDynamicResolution=False\r\n").AppendFormat("ResolutionSizeX={0}\r\nResolutionSizeY={1}\r\nLastUserConfirmedResolutionSizeX={0}\r\nLastUserConfirmedResolutionSizeY={1}\r\n", w, h);
			b.Append("WindowPosX=-1\r\nWindowPosY=-1\r\nFullscreenMode=1\r\nLastConfirmedFullscreenMode=1\r\nPreferredFullscreenMode=1\r\nVersion=5\r\nAudioQualityLevel=0\r\nLastConfirmedAudioQualityLevel=0\r\nFrameRateLimit=0.000000\r\n");
			b.AppendFormat("DesiredScreenWidth={0}\r\nbUseDesiredScreenHeight=False\r\nDesiredScreenHeight={1}\r\nLastUserConfirmedDesiredScreenWidth={0}\r\nLastUserConfirmedDesiredScreenHeight={1}\r\n", w, h);
			b.Append("LastRecommendedScreenWidth=-1.000000\r\nLastRecommendedScreenHeight=-1.000000\r\nLastCPUBenchmarkResult=-1.000000\r\nLastGPUBenchmarkResult=-1.000000\r\nLastGPUBenchmarkMultiplier=1.000000\r\nbUseHDRDisplayOutput=False\r\nHDRDisplayOutputNits=1000\r\n\r\n");
			b.Append("[ScalabilityGroups]\r\nsg.ResolutionQuality=100\r\n").AppendFormat("sg.ViewDistanceQuality={0}\r\nsg.AntiAliasingQuality=3\r\nsg.ShadowQuality={1}\r\nsg.GlobalIlluminationQuality={1}\r\nsg.ReflectionQuality={1}\r\nsg.PostProcessQuality={0}\r\nsg.TextureQuality=3\r\nsg.EffectsQuality={0}\r\nsg.FoliageQuality={0}\r\nsg.ShadingQuality=3\r\nsg.LandscapeQuality=3\r\n\r\n", e, s);
			b.AppendFormat("[DsMenu]\r\nTextures={0}\r\nRender=100\r\nShowFps=1\r\nBuildShaders=1\r\n", t); if (q >= 3) b.AppendFormat("AntiAlias=4\r\nUpscaleQuality={0}\r\nRayTracing=0\r\nVolFog={1}\r\n", q == 3 ? 1 : 3, q == 3 ? 1 : 0); return b.ToString();
		}
	}
}
