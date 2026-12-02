using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Diagnostics;
using System.Linq;
using System.Reflection;
using System.Security.Principal;

using System.Text;
using System.Windows;
using System.Windows.Data;
using System.Windows.Input;
using Microsoft.Win32.TaskScheduler;


namespace MoveToDesktop
{
	class MainViewModel : INotifyPropertyChanged
	{
		public event PropertyChangedEventHandler PropertyChanged;

		protected virtual void OnPropertyChanged(string propertyName)
		{
			PropertyChanged?.Invoke(this, new PropertyChangedEventArgs(propertyName));
		}


		public MainViewModel()
		{
			InstallTaskCommand = new RelayCommand(o =>
			{
				if (!ConfirmTaskLocation())
				{
					return;
				}
				InstallTask();
				OnPropertyChanged(nameof(IsTaskInstalled));
			});
			RemoveTaskCommand = new RelayCommand(o =>
			{
				RemoveTask();
				OnPropertyChanged(nameof(IsTaskInstalled));
			});
		}


		public string Title
		{
			get
			{
				var version = Assembly.GetEntryAssembly().GetName().Version;
				return $"MoveToDesktop {version.Major}.{version.Minor}";
			}
		}

		public bool? SwitchDesktopAfterMove
		{
			get
			{
				return Settings.SwitchDesktopAfterMove;
			}
			set
			{
				if (value.HasValue)
					Settings.SwitchDesktopAfterMove = value.Value;
			}
		}
		public bool? CreateNewDesktopOnMove
		{
			get
			{
				return Settings.CreateNewDesktopOnMove;
			}
			set
			{
				if (value.HasValue)
					Settings.CreateNewDesktopOnMove = value.Value;
			}
		}
		public bool? DeleteEmptyDesktops
		{
			get
			{
				return Settings.DeleteEmptyDesktops;
			}
			set
			{
				if (value.HasValue)
					Settings.DeleteEmptyDesktops = value.Value;
			}
		}
		public bool? HideTray
		{
			get
			{
				return Settings.HideTray;
			}
			set {
				if (value.HasValue)
				{
					Settings.HideTray = value.Value;
					(Application.Current as App)?.ApplyTraySetting();
				}
			}
		}

		public ListCollectionView Keys
		{
			get
			{
				var l = new List<KeyItem>();
				l.Add(new KeyItem()
				{
					Category = "",
					Name = "None",
				});
				foreach (var key in MoveToDesktop.Keys.Modifiers)
				{
					l.Add(new KeyItem()
					{
						Category = "Modifiers",
						Name = key,
					});
				}
				foreach (var key in MoveToDesktop.Keys.BaseKeys)
				{
					l.Add(new KeyItem()
					{
						Category = "Keys",
						Name = key,
					});
				}

				var collection = new ListCollectionView(l);
				collection.GroupDescriptions.Add(new PropertyGroupDescription("Category"));
				return collection;

			}
		}

		private KeyItem GetKey(string key)
		{
			int offset;
			return GetKey(key, out offset);
		}
		private KeyItem GetKey(string key, out int offset)
		{
			for (int i = 0; i < Keys.SourceCollection.Cast<KeyItem>().Count(); i++)
			{
				var item = Keys.SourceCollection.Cast<KeyItem>().ElementAt(i);
				if (string.Compare(item.Name, key, StringComparison.InvariantCultureIgnoreCase) == 0)
				{
					offset = i;
					return item;
				}
			}
			offset = -1;
			return null;
		}


		private int ExtractKey(string key, int offset)
		{
			var keys = key.Split(new char[] { '+' }, StringSplitOptions.RemoveEmptyEntries);
			if (keys.Length > offset)
			{
				int result;
				if (GetKey(keys[offset], out result) != null)
				{
					return result;
				}
			}
			return 0;
		}

		private static readonly string[] ModifierOrder = { "WIN", "CTRL", "ALT", "SHIFT" };

		// Builds the hotkey after the dropdown at <offset> changed to <key>. Modifiers go first
		// and the key last, whichever dropdowns they were picked in (a modifier picked after the
		// key used to be dropped silently). Without a key the hotkey stays unregistered until
		// one is picked.
		private string BuildKey(string hotkey, int key, int offset)
		{
			var parts = new List<string>(hotkey.Split(new char[] { '+' }, StringSplitOptions.RemoveEmptyEntries));
			string chosen = Keys.SourceCollection.Cast<KeyItem>().ElementAt(key).Name;
			if (parts.Count > offset)
			{
				parts[offset] = chosen;
			}
			else
			{
				parts.Add(chosen);
			}

			Func<string, bool> isBaseKey = name => MoveToDesktop.Keys.BaseKeys.Contains(name, StringComparer.OrdinalIgnoreCase);
			var result = ModifierOrder.Where(m => parts.Contains(m, StringComparer.OrdinalIgnoreCase)).ToList();
			// One key: the one just picked, otherwise the one that was already there.
			string baseKey = isBaseKey(chosen) ? chosen : parts.FirstOrDefault(isBaseKey);
			if (baseKey != null)
			{
				result.Add(baseKey);
			}
			return string.Join("+", result);
		}

		// Show the hotkeys as saved (modifiers first, key last). Deferred, because this runs
		// while a dropdown is still updating its selection.
		private void RefreshHotKeys()
		{
			System.Action refresh = () =>
			{
				foreach (var name in new[] { nameof(HotKeyLeft1), nameof(HotKeyLeft2), nameof(HotKeyLeft3), nameof(HotKeyLeft4),
					nameof(HotKeyRight1), nameof(HotKeyRight2), nameof(HotKeyRight3), nameof(HotKeyRight4),
					nameof(HotKeyCycle1), nameof(HotKeyCycle2), nameof(HotKeyCycle3), nameof(HotKeyCycle4) })
				{
					OnPropertyChanged(name);
				}
			};
			if (Application.Current != null)
			{
				Application.Current.Dispatcher.BeginInvoke(refresh);
			}
			else
			{
				refresh();
			}
		}

		public int HotKeyLeft1
		{
			get
			{
				return ExtractKey(Settings.MoveLeft, 0);
			}
			set { Settings.MoveLeft = BuildKey(Settings.MoveLeft, value, 0); RefreshHotKeys(); }
		}

		public int HotKeyLeft2
		{
			get
			{
				return ExtractKey(Settings.MoveLeft, 1);
			}
			set { Settings.MoveLeft = BuildKey(Settings.MoveLeft, value, 1); RefreshHotKeys(); }
		}

		public int HotKeyLeft3
		{
			get
			{
				return ExtractKey(Settings.MoveLeft, 2);
			}
			set { Settings.MoveLeft = BuildKey(Settings.MoveLeft, value, 2); RefreshHotKeys(); }
		}

		public int HotKeyLeft4
		{
			get
			{
				return ExtractKey(Settings.MoveLeft, 3);
			}
			set { Settings.MoveLeft = BuildKey(Settings.MoveLeft, value, 3); RefreshHotKeys(); }
		}

		public int HotKeyRight1
		{
			get
			{
				return ExtractKey(Settings.MoveRight, 0);
			}
			set { Settings.MoveRight = BuildKey(Settings.MoveRight, value, 0); RefreshHotKeys(); }
		}

		public int HotKeyRight2
		{
			get
			{
				return ExtractKey(Settings.MoveRight, 1);
			}
			set { Settings.MoveRight = BuildKey(Settings.MoveRight, value, 1); RefreshHotKeys(); }
		}

		public int HotKeyRight3
		{
			get
			{
				return ExtractKey(Settings.MoveRight, 2);
			}
			set { Settings.MoveRight = BuildKey(Settings.MoveRight, value, 2); RefreshHotKeys(); }
		}

		public int HotKeyRight4
		{
			get
			{
				return ExtractKey(Settings.MoveRight, 3);
			}
			set { Settings.MoveRight = BuildKey(Settings.MoveRight, value, 3); RefreshHotKeys(); }
		}

		public int HotKeyCycle1
		{
			get { return ExtractKey(Settings.CycleDesktops, 0); }
			set { Settings.CycleDesktops = BuildKey(Settings.CycleDesktops, value, 0); RefreshHotKeys(); }
		}

		public int HotKeyCycle2
		{
			get { return ExtractKey(Settings.CycleDesktops, 1); }
			set { Settings.CycleDesktops = BuildKey(Settings.CycleDesktops, value, 1); RefreshHotKeys(); }
		}

		public int HotKeyCycle3
		{
			get { return ExtractKey(Settings.CycleDesktops, 2); }
			set { Settings.CycleDesktops = BuildKey(Settings.CycleDesktops, value, 2); RefreshHotKeys(); }
		}

		public int HotKeyCycle4
		{
			get { return ExtractKey(Settings.CycleDesktops, 3); }
			set { Settings.CycleDesktops = BuildKey(Settings.CycleDesktops, value, 3); RefreshHotKeys(); }
		}

		public ICommand RestartRunnerCommand { get; internal set; } = new RelayCommand(o =>
		{
			RunHelper.Exit();
			RunHelper.Start();
		});


		private static readonly string taskName = "MoveToDesktop";
		private static readonly string taskDescription = "Start MoveToDesktop as Administrator for all users";

		public static Task Task
		{
			get
			{
				using (TaskService ts = new TaskService())
				{
					return ts.FindTask(taskName, false);
				}
			}
		}

		public bool IsTaskInstalled
		{
			get { return Task != null; }
		}

		public static bool IsAdministrator
		{
			get
			{
				WindowsIdentity identity = WindowsIdentity.GetCurrent();
				WindowsPrincipal principal = new WindowsPrincipal(identity);
				return principal.IsInRole(WindowsBuiltInRole.Administrator);
			}
		}

		public ICommand InstallTaskCommand { get; private set; }
		public ICommand RemoveTaskCommand { get; private set; }

		// The logon task runs MoveToDesktop as administrator. If its folder can be changed
		// without admin rights (Downloads, Desktop, ...), any program could replace the files
		// there and gain admin rights at the next logon. Program Files is admin-only.
		private static bool ConfirmTaskLocation()
		{
			string folder = AppDomain.CurrentDomain.BaseDirectory;
			var protectedFolders = new[]
			{
				Environment.GetEnvironmentVariable("ProgramW6432"),
				Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles),
				Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86),
			};
			if (protectedFolders.Any(root => !string.IsNullOrEmpty(root) &&
				folder.StartsWith(root.TrimEnd('\\') + "\\", StringComparison.OrdinalIgnoreCase)))
			{
				return true;
			}
			return MessageBox.Show(
				"The startup task runs MoveToDesktop as administrator.\n\n" +
				$"MoveToDesktop is in \"{folder}\". Programs without admin rights may be able to change files there " +
				"and so gain admin rights at your next logon. Moving the MoveToDesktop folder to C:\\Program Files first is safer.\n\n" +
				"Install the startup task anyway?",
				"MoveToDesktop", MessageBoxButton.YesNo, MessageBoxImage.Warning, MessageBoxResult.No) == MessageBoxResult.Yes;
		}

		public static void InstallTask()
		{ 
			if (!IsAdministrator)
			{
				if (Process.Start(new ProcessStartInfo()
				{
					FileName = Assembly.GetExecutingAssembly().Location,
					UseShellExecute = true,
					Verb = "runas",
					Arguments = "--install-task",
				}) != null)
				{
					Application.Current.Shutdown();
				}
				return;
			}
			using (TaskService ts = new TaskService())
			{
				TaskDefinition td = ts.NewTask();
				td.RegistrationInfo.Description = taskDescription;

				td.Triggers.Add(new LogonTrigger());

				// Create an action that will launch Notepad whenever the trigger fires
				td.Actions.Add(new ExecAction(Assembly.GetExecutingAssembly().Location));

				//td.Settings.RunOnlyIfLoggedOn = true;
				td.Principal.RunLevel = TaskRunLevel.Highest;

				// Register the task in the root folder
				ts.RootFolder.RegisterTaskDefinition(taskName, td);

				// Force the view
				Settings.FirstTime = true;
				Task.Run();
				Application.Current.Shutdown();
			}
		}

		public static void RemoveTask() { 
			if (!IsAdministrator)
			{
				if (Process.Start(new ProcessStartInfo()
				{
					FileName = Assembly.GetExecutingAssembly().Location,
					UseShellExecute = true,
					Verb = "runas",
					Arguments = "--remove-task",
				}) != null)
				{
					Application.Current.Shutdown();
				}
				return;
			}
			using (TaskService ts = new TaskService())
			{
				try
				{
					ts.RootFolder.DeleteTask(taskName);
				}
				catch
				{
					
				}
			}
		}

	}
}
