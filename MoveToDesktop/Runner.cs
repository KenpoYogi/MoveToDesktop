using System;
using System.IO;

namespace MoveToDesktop
{
	internal class Runner
	{
		public string Architecture { get; set; }

		public string FileName => $"MoveToDesktop.{Architecture}.exe";

		// The runners and their hook DLLs ship next to MoveToDesktop.exe. They are not
		// extracted to %TEMP%: when MoveToDesktop runs as administrator, any process of
		// the user could replace files there before they are started or loaded.
		public string RunnerPath => Path.Combine(AppDomain.CurrentDomain.BaseDirectory, FileName);

		public string Mutex { get; set; }

		public string ProcessName => $"MoveToDesktop.{Architecture}";
	}
}
