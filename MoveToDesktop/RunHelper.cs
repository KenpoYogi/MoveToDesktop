using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.ConstrainedExecution;
using System.Runtime.InteropServices;
using System.Security;
using System.Text;
using System.Threading;

namespace MoveToDesktop
{

	internal class RunHelper
	{
		

		private static readonly bool _is64BitOperatingSystem = Is64BitOperatingSystem();


		private static IEnumerable<Runner> Runners = new List<Runner>()
		{
			new Runner()
			{
				Architecture = "x86",
				Mutex = Settings.MutexX86,
			},
			_is64BitOperatingSystem ? new Runner()
			{
				Architecture = "x64",
				Mutex = Settings.MutexX64,
			} : null,
		}.Where(runner => runner != null).ToList();


		public static void Exit()
		{
			KillInstances();
		}

		public static void Start()
		{
			// Kill existing Instances
			Exit();

			// Start all instances
			StartInstances();
		}

		private static void StartInstances()
		{
			foreach (var runner in Runners)
			{
				StartInstance(runner);
			}
		}

		private static void KillInstances()
		{
			foreach (var runner in Runners)
			{
				KillInstances(runner);
			}
		}


		private static void StartInstance(Runner runner)
		{
			if (!File.Exists(runner.RunnerPath))
			{
				throw new FileNotFoundException($"{runner.FileName} must be in the same folder as MoveToDesktop.exe.", runner.RunnerPath);
			}
			Process.Start(new ProcessStartInfo()
			{
				FileName = runner.RunnerPath,
				WorkingDirectory = Path.GetDirectoryName(runner.RunnerPath),
				UseShellExecute = true,
			});
		}



		[DllImport("kernel32.dll")]
		static extern IntPtr OpenMutex(uint dwDesiredAccess, bool bInheritHandle, string lpName);

		const UInt32 MUTEX_ALL_ACCESS = 0x1F0001;

		[DllImport("user32.dll")]
		static extern bool PostThreadMessage(uint threadId, uint msg, IntPtr wParam, IntPtr lParam);

		const uint WM_QUIT = 0x0012;

		[DllImport("kernel32.dll", SetLastError = true)]
		[ReliabilityContract(Consistency.WillNotCorruptState, Cer.Success)]
		[SuppressUnmanagedCodeSecurity]
		[return: MarshalAs(UnmanagedType.Bool)]
		static extern bool CloseHandle(IntPtr hObject);


		private static bool KillInstances(Runner runner)
		{
			var mutex = OpenMutex(MUTEX_ALL_ACCESS, false, runner.Mutex);

			if (mutex == IntPtr.Zero)
			{
				return true;
			}
			else
			{
				CloseHandle(mutex);

				try
				{
					foreach (var process in Process.GetProcessesByName(runner.ProcessName))
					{
						// Ask the runner to quit, so it removes its hooks and gets other programs to
						// unload its hook DLL (which otherwise keeps the install folder locked).
						// Kill it only if it doesn't respond.
						foreach (ProcessThread thread in process.Threads)
						{
							PostThreadMessage((uint)thread.Id, WM_QUIT, IntPtr.Zero, IntPtr.Zero);
						}
						if (!process.WaitForExit(3000))
						{
							process.Kill();
						}
						// Wait, so a runner started right after this doesn't find the old one's
						// mutex or hotkeys still taken.
						process.WaitForExit(5000);
					}
				}
				catch
				{
					
				}
				return true;
			}



		}


		





		[DllImport("kernel32.dll")]
		static extern IntPtr GetCurrentProcess();

		[DllImport("kernel32.dll")]
		static extern IntPtr GetModuleHandle(string moduleName);

		[DllImport("kernel32")]
		static extern IntPtr GetProcAddress(IntPtr hModule, string procName);

		[DllImport("kernel32.dll")]
		static extern bool IsWow64Process(IntPtr hProcess, out bool wow64Process);

		public static bool Is64BitOperatingSystem()
		{
			// Check if this process is natively an x64 process. If it is, it will only run on x64 environments, thus, the environment must be x64.
			if (IntPtr.Size == 8)
				return true;
			// Check if this process is an x86 process running on an x64 environment.
			IntPtr moduleHandle = GetModuleHandle("kernel32");
			if (moduleHandle != IntPtr.Zero)
			{
				IntPtr processAddress = GetProcAddress(moduleHandle, "IsWow64Process");
				if (processAddress != IntPtr.Zero)
				{
					bool result;
					if (IsWow64Process(GetCurrentProcess(), out result) && result)
						return true;
				}
			}
			// The environment must be an x86 environment.
			return false;
		}
	}
}
