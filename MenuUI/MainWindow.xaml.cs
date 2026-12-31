using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.IO.MemoryMappedFiles;
using System.IO.Pipes;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Threading;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;
using System.Windows.Media;
using System.Windows.Threading;
using System.Xml.Linq;
using Microsoft.Win32;

namespace MenuUI
{
    public partial class MainWindow : Window
    {

        [DllImport("user32.dll")]
        public static extern short GetAsyncKeyState(int vKey);

        [DllImport("user32.dll")]
        static extern IntPtr GetDC(IntPtr hwnd);

        [DllImport("user32.dll")]
        static extern int ReleaseDC(IntPtr hwnd, IntPtr hdc);

        [DllImport("gdi32.dll")]
        static extern uint GetPixel(IntPtr hdc, int nXPos, int nYPos);

        [DllImport("user32.dll")]
        static extern void mouse_event(uint dwFlags, uint dx, uint dy, uint dwData, int dwExtraInfo);

        [DllImport("user32.dll")]
        public static extern void keybd_event(byte bVk, byte bScan, uint dwFlags, uint dwExtraInfo);

        const uint KEYEVENTF_KEYUP = 0x0002;

        [DllImport("user32.dll")]
        static extern int GetSystemMetrics(int nIndex);

        [DllImport("ntdll.dll")]
        public static extern int NtSuspendProcess(IntPtr processHandle);

        [DllImport("ntdll.dll")]
        public static extern int NtResumeProcess(IntPtr processHandle);

        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern IntPtr OpenProcess(uint processAccess, bool bInheritHandle, int processId);

        [DllImport("kernel32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
        static extern bool QueryFullProcessImageName(IntPtr hProcess, int dwFlags, System.Text.StringBuilder lpExeName, ref int lpdwSize);

        [DllImport("psapi.dll", SetLastError = true)]
        static extern bool EnumProcessModulesEx(IntPtr hProcess, [Out] IntPtr[] lphModule, uint cb, out uint lpcbNeeded, uint dwFilterFlag);

        [DllImport("psapi.dll", SetLastError = true, CharSet = CharSet.Unicode)]
        static extern uint GetModuleBaseName(IntPtr hProcess, IntPtr hModule, System.Text.StringBuilder lpBaseName, uint nSize);

        [DllImport("kernel32.dll", SetLastError = true)]
        static extern IntPtr VirtualAllocEx(IntPtr hProcess, IntPtr lpAddress, uint dwSize, uint flAllocationType, uint flProtect);

        [DllImport("kernel32.dll", SetLastError = true)]
        static extern bool WriteProcessMemory(IntPtr hProcess, IntPtr lpBaseAddress, byte[] lpBuffer, uint nSize, out IntPtr lpNumberOfBytesWritten);

        [DllImport("kernel32.dll", SetLastError = true)]
        static extern bool VirtualFreeEx(IntPtr hProcess, IntPtr lpAddress, uint dwSize, uint dwFreeType);

        [DllImport("kernel32.dll", SetLastError = true)]
        static extern IntPtr CreateRemoteThread(IntPtr hProcess, IntPtr lpThreadAttributes, uint dwStackSize, IntPtr lpStartAddress, IntPtr lpParameter, uint dwCreationFlags, out uint lpThreadId);

        [DllImport("kernel32.dll", CharSet = CharSet.Unicode)]
        static extern IntPtr GetModuleHandle(string lpModuleName);

        [DllImport("kernel32.dll", CharSet = CharSet.Ansi)]
        static extern IntPtr GetProcAddress(IntPtr hModule, string procName);

        [DllImport("kernel32.dll")]
        static extern uint WaitForSingleObject(IntPtr hHandle, uint dwMilliseconds);

        [DllImport("advapi32.dll", SetLastError = true, CharSet = CharSet.Unicode)]
        static extern bool ConvertStringSecurityDescriptorToSecurityDescriptor(string StringSecurityDescriptor, uint StringSDRevision, out IntPtr SecurityDescriptor, out uint SecurityDescriptorSize);

        [DllImport("advapi32.dll", SetLastError = true)]
        static extern bool GetSecurityDescriptorSacl(IntPtr pSecurityDescriptor, out bool lpbSaclPresent, out IntPtr pSacl, out bool lpbSaclDefaulted);

        [DllImport("advapi32.dll", SetLastError = true)]
        static extern uint SetSecurityInfo(IntPtr handle, int ObjectType, uint SecurityInfo, IntPtr psidOwner, IntPtr psidGroup, IntPtr pDacl, IntPtr pSacl);

        [DllImport("kernel32.dll", SetLastError = true)]
        static extern IntPtr LocalFree(IntPtr hMem);

        [DllImport("kernel32.dll", SetLastError = true)]
        public static extern bool CloseHandle(IntPtr hObject);

        [DllImport("kernel32.dll", CharSet = CharSet.Unicode)]
        static extern IntPtr CreateJobObject(IntPtr lpJobAttributes, string lpName);

        [DllImport("kernel32.dll")]
        static extern bool SetInformationJobObject(IntPtr hJob, int infoType, IntPtr lpJobObjectInfo, uint cbJobObjectInfoLength);

        [DllImport("kernel32.dll", SetLastError = true)]
        static extern bool AssignProcessToJobObject(IntPtr hJob, IntPtr hProcess);

        [StructLayout(LayoutKind.Sequential)]
        struct JOBOBJECT_BASIC_LIMIT_INFORMATION
        {
            public long PerProcessUserTimeLimit;
            public long PerJobUserTimeLimit;
            public uint LimitFlags;
            public UIntPtr MinimumWorkingSetSize;
            public UIntPtr MaximumWorkingSetSize;
            public uint ActiveProcessLimit;
            public UIntPtr Affinity;
            public uint PriorityClass;
            public uint SchedulingClass;
        }

        [StructLayout(LayoutKind.Sequential)]
        struct IO_COUNTERS
        {
            public ulong ReadOperationCount;
            public ulong WriteOperationCount;
            public ulong OtherOperationCount;
            public ulong ReadTransferCount;
            public ulong WriteTransferCount;
            public ulong OtherTransferCount;
        }

        [StructLayout(LayoutKind.Sequential)]
        struct JOBOBJECT_EXTENDED_LIMIT_INFORMATION
        {
            public JOBOBJECT_BASIC_LIMIT_INFORMATION BasicLimitInformation;
            public IO_COUNTERS IoInfo;
            public UIntPtr ProcessMemoryLimit;
            public UIntPtr JobMemoryLimit;
            public UIntPtr PeakProcessMemoryUsed;
            public UIntPtr PeakJobMemoryUsed;
        }

        const int JobObjectExtendedLimitInformation = 9;
        const uint JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE = 0x00002000;
        private IntPtr childJobHandle = IntPtr.Zero;

        [StructLayout(LayoutKind.Sequential)]
        public struct MAGCOLOREFFECT
        {
            [MarshalAs(UnmanagedType.ByValArray, SizeConst = 25)]
            public float[] transform;
        }

        [DllImport("Magnification.dll", CallingConvention = CallingConvention.Winapi, SetLastError = true)]
        static extern bool MagInitialize();

        [DllImport("Magnification.dll", CallingConvention = CallingConvention.Winapi, SetLastError = true)]
        static extern bool MagUninitialize();

        [DllImport("Magnification.dll", CallingConvention = CallingConvention.Winapi, SetLastError = true)]
        static extern bool MagSetFullscreenColorEffect(ref MAGCOLOREFFECT pEffect);

        [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Ansi)]
        public struct GAMMA_RAMP
        {
            [MarshalAs(UnmanagedType.ByValArray, SizeConst = 256)] public ushort[] Red;
            [MarshalAs(UnmanagedType.ByValArray, SizeConst = 256)] public ushort[] Green;
            [MarshalAs(UnmanagedType.ByValArray, SizeConst = 256)] public ushort[] Blue;
        }

        [DllImport("gdi32.dll")]
        static extern bool GetDeviceGammaRamp(IntPtr hDC, ref GAMMA_RAMP lpRamp);

        [DllImport("gdi32.dll")]
        static extern bool SetDeviceGammaRamp(IntPtr hDC, ref GAMMA_RAMP lpRamp);

        private bool isVisualFxEnabled = false;
        private bool magInitialized = false;
        private bool hasSavedGamma = false;
        private GAMMA_RAMP originalGammaRamp;
        private bool suppressVisualEvents = false;
        private int bindVisualFx = 0;
        private int bindGfxWireframe = 0;
        private int bindGfxSeeThrough = 0;
        private int bindGfxNoDepthWrite = 0;
        private int bindGfxNoCull = 0;
        private int bindGfxDepthBias = 0;
        private int bindGfxHideGeo = 0;

        const uint PROCESS_SUSPEND_RESUME = 0x0800;

        [StructLayout(LayoutKind.Sequential)]
        public struct POINT
        {
            public int X;
            public int Y;
        }

        [DllImport("user32.dll")]
        public static extern bool GetCursorPos(out POINT lpPoint);

        const uint MOUSEEVENTF_LEFTDOWN = 0x0002;
        const uint MOUSEEVENTF_LEFTUP = 0x0004;
        const int SM_CXSCREEN = 0;
        const int SM_CYSCREEN = 1;

        private bool isGodModeEnabled = false;
        private bool isAutoClick = false;
        private bool isHoldL = false;
        private bool isHoldR = false;
        private bool isLuaRunning = false;
        private volatile bool isTriggerEnabled = false;
        private volatile int bindTrigger = 0x06;
        private volatile int bindProcessFreeze = 0;
        private volatile bool isProcessFreezeEnabled = false;
        private volatile int currentTriggerThreshold = 35;
        private volatile bool isTriggerFollowMouse = false;
        private int bindLagToggle = 0x75;
        private volatile int bindTimeDilation = 0;
        private volatile bool isTimeDilationEnabled = false;
        private volatile int timeDilationMs = 50;
        private string currentDirection = "outbound";
        private bool isDropModeEnabled = false;
        private bool isLagSoundEnabled = true;
        private bool isLagCounterEnabled = false;
        private DispatcherTimer lagCounterTimer;
        private int lagCounterSeconds = 0;
        private Window lagOverlayWindow;
        private TextBlock lagOverlayText;
        private int bindDirectionToggle = 0;
        private MediaPlayer lagAudioPlayer = new MediaPlayer();
        private string lagStartSoundPath = null;
        private string lagStopSoundPath = null;
        private System.Media.SoundPlayer inSoundPlayer = null;
        private System.Media.SoundPlayer outSoundPlayer = null;
        private bool isPartialDropEnabled = false;
        private bool isRemapperEnabled = false;
        private int bindRemapperTrigger = 0;
        private int bindRemapperTarget = 0;
        private bool wasRemapperTriggerDown = false;

        private readonly CancellationTokenSource appCts = new CancellationTokenSource();
        private readonly SemaphoreSlim pyPipeLock = new SemaphoreSlim(1, 1);
        private Process cppEngineProcess = null;
        private Process pyLagProcess = null;
        private string extractedCppExePath = null;
        private volatile string selectedTargetProcessName = "";
        private bool isClosing = false;

        private int bindEsp = 0;
        private int bindGodMode = 0;
        private int bindAddCoord = 0;
        private int bindAutoClick = 0;
        private int bindHoldL = 0;
        private int bindHoldR = 0;
        private int bindLuaRun = 0;
        private int bindLuaStop = 0;

        private Dictionary<string, int> tpBinds = new Dictionary<string, int>();

        private Dictionary<string, (string addrX, string addrY, string addrZ)> tpCoords = new Dictionary<string, (string, string, string)>();

        private Dictionary<int, bool> keyStates = new Dictionary<int, bool>();

        private Button currentBindingButton = null;
        private string currentBindingAction = "";
        private string previousBindingContent = "";
        private DispatcherTimer keyTimer;

        private const string RegistryKeyPath = @"Software\NullShift";
        private string currentTheme = "Dark";
        private bool isAlwaysOnTop = false;
        private bool isVulkanLayerEnabled = false;
        private bool isDx9ProxyActive = false;
        private int attachedGfxPid = 0;
        private string deployedDx9ProxyPath = null;
        private MemoryMappedFile vulkanConfigMmf = null;
        private string vulkanLayerManifestPath = null;
        private string lagSfxDir = null;
        private Button activeTabButton = null;
        private DispatcherTimer liveValueTimer;
        private bool isReadingLive = false;
        private bool isScanActive = false;

        private static string RegGet(string valueName, string fallback = "")
        {
            try
            {
                using (var key = Registry.CurrentUser.OpenSubKey(RegistryKeyPath))
                {
                    if (key != null)
                    {
                        var val = key.GetValue(valueName) as string;
                        if (val != null) return val;
                    }
                }
            }
            catch { }
            return fallback;
        }

        private static void RegSet(string valueName, string value)
        {
            try
            {
                using (var key = Registry.CurrentUser.CreateSubKey(RegistryKeyPath))
                {
                    key?.SetValue(valueName, value ?? "", RegistryValueKind.String);
                }
            }
            catch { }
        }

        private class MemoryCardItem
        {
            public string Id { get; set; }
            public Border RootCard { get; set; }
            public TextBox NameBox { get; set; }
            public TextBox AddrBox { get; set; }
            public ComboBox TypeCombo { get; set; }
            public TextBlock LiveText { get; set; }
            public TextBox ValueBox { get; set; }
            public Button LockBtn { get; set; }
            public bool IsLocked { get; set; }

            public string GetTypeCode()
            {
                if (TypeCombo.SelectedIndex == 1) return "FLOAT";
                if (TypeCombo.SelectedIndex == 2) return "DOUBLE";
                return "INT";
            }
        }
        private readonly List<MemoryCardItem> memoryCards = new List<MemoryCardItem>();
        private int memoryCardSeq = 0;

        private class CtEntry
        {
            public string Description { get; set; }
            public string ModuleName { get; set; }
            public string BaseAddress { get; set; }
            public string Offsets { get; set; }
            public override string ToString()
            {
                string ptr = string.IsNullOrEmpty(Offsets) ? BaseAddress : $"{BaseAddress} -> [{Offsets}]";
                string mod = string.IsNullOrEmpty(ModuleName) ? "" : $"{ModuleName}+";
                return $"{Description} | {mod}{ptr}";
            }
        }
        private readonly List<CtEntry> importedCtEntries = new List<CtEntry>();

        public MainWindow()
        {
            var dummy = typeof(ICSharpCode.AvalonEdit.TextEditor);

            InitializeComponent();
            activeTabButton = TabSystemBtn;
            this.PreviewMouseDown += Window_PreviewMouseDown;
            this.Closing += Window_Closing;
            ProcessComboBox.SelectionChanged += (s, e) =>
            {
                UpdateSelectedProcessName();
                if (ProcessComboBox.SelectedItem != null)
                {
                    TryLoadGameProfile(ProcessComboBox.SelectedItem.ToString());
                }
            };

            LoadSavedTheme();
            LoadSavedUiPrefs();
            InitChildProcessJob();
            AddMemoryCard("Health", "0x0", "INT", "100");
            LoadConfigsList();
            SetupLagCounter();
            AddLog("NullShift initialized. Starting engines...");

            StartLogServer();
            StartTriggerBotLoop();
            StartProcessFreezerLoop();
            StartTimeDilationLoop();

            keyTimer = new DispatcherTimer();
            keyTimer.Interval = TimeSpan.FromMilliseconds(10);
            keyTimer.Tick += KeyTimer_Tick;
            keyTimer.Start();

            liveValueTimer = new DispatcherTimer();
            liveValueTimer.Interval = TimeSpan.FromMilliseconds(600);
            liveValueTimer.Tick += LiveValueTimer_Tick;
            liveValueTimer.Start();

            this.ContentRendered += (s, e) =>
            {
                Task.Run(() =>
                {
                    PrepareLagSounds();
                    ExtractAndRunEngine();
                });
                RefreshProcessesAsync();
            };
        }

        private void InitChildProcessJob()
        {
            try
            {
                childJobHandle = CreateJobObject(IntPtr.Zero, null);
                if (childJobHandle == IntPtr.Zero) return;

                var info = new JOBOBJECT_EXTENDED_LIMIT_INFORMATION();
                info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;

                int len = Marshal.SizeOf(typeof(JOBOBJECT_EXTENDED_LIMIT_INFORMATION));
                IntPtr ptr = Marshal.AllocHGlobal(len);
                try
                {
                    Marshal.StructureToPtr(info, ptr, false);
                    SetInformationJobObject(childJobHandle, JobObjectExtendedLimitInformation, ptr, (uint)len);
                }
                finally
                {
                    Marshal.FreeHGlobal(ptr);
                }
            }
            catch { }
        }

        private void BindProcessToJob(Process proc)
        {
            if (proc == null || childJobHandle == IntPtr.Zero) return;
            try { AssignProcessToJobObject(childJobHandle, proc.Handle); } catch { }
        }

        private static void KillProcessTreeByName(string imageName)
        {
            try
            {
                using (var p = Process.Start(new ProcessStartInfo
                {
                    FileName = "taskkill.exe",
                    Arguments = $"/F /T /IM {imageName}",
                    CreateNoWindow = true,
                    UseShellExecute = false,
                    WindowStyle = ProcessWindowStyle.Hidden
                }))
                {
                    p?.WaitForExit(1500);
                }
            }
            catch { }
        }

        private static void KillProcessTreeByPid(int pid)
        {
            try
            {
                using (var p = Process.Start(new ProcessStartInfo
                {
                    FileName = "taskkill.exe",
                    Arguments = $"/F /T /PID {pid}",
                    CreateNoWindow = true,
                    UseShellExecute = false,
                    WindowStyle = ProcessWindowStyle.Hidden
                }))
                {
                    p?.WaitForExit(1500);
                }
            }
            catch { }
        }

        private void RefreshProcessesAsync()
        {
            Task.Run(() =>
            {
                var names = new List<string>();
                foreach (var p in Process.GetProcesses())
                {
                    try
                    {
                        if (p.MainWindowHandle != IntPtr.Zero && !string.IsNullOrEmpty(p.MainWindowTitle))
                        {
                            names.Add($"{p.ProcessName}.exe");
                        }
                    }
                    catch { }
                    finally { p.Dispose(); }
                }
                names.Sort(StringComparer.OrdinalIgnoreCase);

                if (isClosing) return;
                Dispatcher.BeginInvoke(new Action(() =>
                {
                    ProcessComboBox.Items.Clear();
                    foreach (var name in names) ProcessComboBox.Items.Add(name);
                    if (ProcessComboBox.Items.Count > 0) ProcessComboBox.SelectedIndex = 0;
                    UpdateSelectedProcessName();
                    StatusText.Text = "System ready.";
                }));
            });
        }

        private void LoadSavedTheme()
        {
            string saved = RegGet("Theme", "Dark").Trim();
            ApplyTheme((saved == "Blue" || saved == "Dark") ? saved : "Dark", false);
        }

        private void SelectTheme_Click(object sender, RoutedEventArgs e)
        {
            if (sender is Button btn && btn.Tag != null)
            {
                ApplyTheme(btn.Tag.ToString(), true);
            }
        }

        private void ApplyTheme(string theme, bool logChange)
        {
            currentTheme = theme;
            var bc = new BrushConverter();
            Action<string, string> setBrush = (key, hex) =>
            {
                this.Resources[key] = (SolidColorBrush)bc.ConvertFrom(hex);
            };

            if (theme == "Blue")
            {
                setBrush("BgWindow", "#0B0D13");
                setBrush("BgHeader", "#10131D");
                setBrush("BgSidebar", "#0E111A");
                setBrush("BgCard", "#121520");
                setBrush("BgInput", "#0D1018");
                setBrush("BgControl", "#171C2B");
                setBrush("BgHover", "#1B2132");
                setBrush("BgTabActive", "#1A2234");
                setBrush("BorderSubtle", "#1F2436");
                setBrush("BorderInput", "#23293E");
                setBrush("TextPrimary", "#F8FAFC");
                setBrush("TextSecondary", "#94A3B8");
                setBrush("TextMuted", "#64748B");
                setBrush("AccentPrimary", "#38BDF8");
                setBrush("AccentSecondary", "#38BDF8");
                setBrush("AccentBadgeBg", "#17253B");

                if (ThemeBadgeText != null) ThemeBadgeText.Text = "MIDNIGHT BLUE";
                if (BtnThemeBlue != null) BtnThemeBlue.BorderBrush = (Brush)bc.ConvertFrom("#38BDF8");
                if (BtnThemeDark != null) BtnThemeDark.BorderBrush = (Brush)bc.ConvertFrom("#1F2436");
            }
            else
            {
                setBrush("BgWindow", "#09090B");
                setBrush("BgHeader", "#0D0D10");
                setBrush("BgSidebar", "#0C0C0F");
                setBrush("BgCard", "#121216");
                setBrush("BgInput", "#0A0A0D");
                setBrush("BgControl", "#1C1C22");
                setBrush("BgHover", "#1F1F26");
                setBrush("BgTabActive", "#1F1F27");
                setBrush("BorderSubtle", "#22222A");
                setBrush("BorderInput", "#27272F");
                setBrush("TextPrimary", "#F4F4F5");
                setBrush("TextSecondary", "#A1A1AA");
                setBrush("TextMuted", "#71717A");
                setBrush("AccentPrimary", "#E4E4E7");
                setBrush("AccentSecondary", "#A1A1AA");
                setBrush("AccentBadgeBg", "#1F1F26");

                if (ThemeBadgeText != null) ThemeBadgeText.Text = "PURE DARK";
                if (BtnThemeDark != null) BtnThemeDark.BorderBrush = (Brush)bc.ConvertFrom("#E4E4E7");
                if (BtnThemeBlue != null) BtnThemeBlue.BorderBrush = (Brush)bc.ConvertFrom("#27272F");
            }

            RegSet("Theme", theme);
            if (logChange) AddLog($"[THEME] Switched to {(theme == "Blue" ? "Midnight Blue" : "Pure Dark")}.");
        }

        private void UpdateSelectedProcessName()
        {
            if (ProcessComboBox.SelectedItem != null)
            {
                selectedTargetProcessName = ProcessComboBox.SelectedItem.ToString().Replace(".exe", "");
            }
            else
            {
                selectedTargetProcessName = "";
            }
        }

        private void PrepareLagSounds()
        {
            try
            {
                lagSfxDir = Path.Combine(Path.GetTempPath(), "NullShiftSFX_v2");
                Directory.CreateDirectory(lagSfxDir);

                string[] presets = { "CHRONO", "DIGITAL", "SLOWMO", "EMP", "CRYSTAL", "VOID", "MECH", "QUANTUM" };
                foreach (string p in presets)
                {
                    string startPath = Path.Combine(lagSfxDir, $"{p}_start.wav");
                    string stopPath = Path.Combine(lagSfxDir, $"{p}_stop.wav");
                    if (!File.Exists(startPath)) GenerateLagSfxWav(startPath, p, true);
                    if (!File.Exists(stopPath)) GenerateLagSfxWav(stopPath, p, false);
                }

                lagStartSoundPath = Path.Combine(lagSfxDir, "CHRONO_start.wav");
                lagStopSoundPath = Path.Combine(lagSfxDir, "CHRONO_stop.wav");

                inSoundPlayer = new System.Media.SoundPlayer(Properties.Resources.in_sound);
                inSoundPlayer.LoadAsync();
                outSoundPlayer = new System.Media.SoundPlayer(Properties.Resources.out_sound);
                outSoundPlayer.LoadAsync();
            }
            catch { }
        }

        private static void GenerateLagSfxWav(string path, string preset, bool isStart)
        {
            const int sampleRate = 44100;
            double duration = (preset == "CHRONO" || preset == "VOID") ? 0.65 : (preset == "SLOWMO" ? 0.58 : 0.45);
            int totalSamples = (int)(sampleRate * duration);
            short[] pcm = new short[totalSamples];
            double phase1 = 0.0, phase2 = 0.0, phase3 = 0.0;
            uint rng = (uint)(preset.GetHashCode() ^ (isStart ? 0x5A17 : 0x3C91));

            for (int i = 0; i < totalSamples; i++)
            {
                double t = (double)i / sampleRate;
                double u = (double)i / totalSamples;
                double env = Math.Min(1.0, t / 0.012) * Math.Pow(1.0 - u, 1.35);
                double sample = 0.0;

                rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
                double noise = ((rng & 0xFFFF) / 32768.0) - 1.0;

                switch (preset)
                {
                    case "CHRONO":
                        {
                            double f1 = isStart ? 360.0 * Math.Pow(0.11, u) : 45.0 * Math.Pow(9.5, u);
                            double f2 = isStart ? 110.0 * Math.Pow(0.32, u) : 38.0 * Math.Pow(4.2, u);
                            phase1 += 2.0 * Math.PI * f1 / sampleRate;
                            phase2 += 2.0 * Math.PI * f2 / sampleRate;
                            double sub = Math.Sin(phase2) * 0.68;
                            double warp = Math.Sin(phase1 + Math.Sin(phase2 * 2.0) * 1.4) * 0.45;
                            double tick = (isStart && u < 0.14) ? Math.Sin(2.0 * Math.PI * 1900.0 * t) * Math.Exp(-t * 45.0) * 0.55 :
                                          (!isStart && u > 0.72) ? Math.Sin(2.0 * Math.PI * 1320.0 * t) * Math.Exp(-(u - 0.72) * 14.0) * 0.5 : 0.0;
                            sample = (sub + warp + tick) * env;
                            break;
                        }
                    case "DIGITAL":
                        {
                            double[] notes = isStart ? new[] { 1046.5, 784.0, 523.25, 349.23, 196.0 } : new[] { 220.0, 392.0, 587.33, 880.0, 1318.5 };
                            int idx = Math.Min(notes.Length - 1, (int)(u * notes.Length));
                            double freq = notes[idx];
                            phase1 += 2.0 * Math.PI * freq / sampleRate;
                            phase2 += 2.0 * Math.PI * (freq * 0.5) / sampleRate;
                            double sq = (Math.Sin(phase1) >= 0 ? 1.0 : -1.0) * 0.42;
                            double tri = (2.0 / Math.PI) * Math.Asin(Math.Sin(phase2)) * 0.38;
                            double crush = Math.Round((sq + tri) * 5.0) / 5.0;
                            sample = (crush + noise * 0.08 * (1.0 - u)) * env;
                            break;
                        }
                    case "SLOWMO":
                        {
                            double f1 = isStart ? 520.0 * Math.Pow(0.14, u * u) : 75.0 * Math.Pow(7.2, Math.Sqrt(u));
                            double f2 = f1 * 1.498;
                            phase1 += 2.0 * Math.PI * f1 / sampleRate;
                            phase2 += 2.0 * Math.PI * f2 / sampleRate;
                            double saw = 2.0 * ((phase1 / (2.0 * Math.PI)) % 1.0) - 1.0;
                            double sine = Math.Sin(phase2);
                            sample = (saw * 0.35 + sine * 0.55) * env;
                            break;
                        }
                    case "EMP":
                        {
                            double f1 = isStart ? 980.0 * Math.Exp(-u * 3.8) + 38.0 : 42.0 + 820.0 * (u * u);
                            phase1 += 2.0 * Math.PI * f1 / sampleRate;
                            phase2 += 2.0 * Math.PI * 52.0 / sampleRate;
                            double zap = Math.Tanh(Math.Sin(phase1) * 2.8) * 0.55;
                            double hum = Math.Sin(phase2) * 0.45 * (isStart ? (1.0 - u) : u);
                            double burst = (isStart && u < 0.18) ? noise * Math.Exp(-u * 22.0) * 0.7 : (!isStart && u > 0.78 ? noise * 0.25 : 0.0);
                            sample = (zap + hum + burst) * env;
                            break;
                        }
                    case "CRYSTAL":
                        {
                            double baseF = isStart ? 1760.0 * (1.0 - 0.55 * u) : 660.0 * (1.0 + 1.45 * u);
                            phase1 += 2.0 * Math.PI * baseF / sampleRate;
                            phase2 += 2.0 * Math.PI * (baseF * 1.25) / sampleRate;
                            phase3 += 2.0 * Math.PI * (baseF * 1.5) / sampleRate;
                            double shimmer = (Math.Sin(phase1) * 0.42 + Math.Sin(phase2) * 0.33 + Math.Sin(phase3) * 0.28);
                            double sparkle = Math.Sin(2.0 * Math.PI * 24.0 * t) * 0.25 + 0.75;
                            sample = shimmer * sparkle * env;
                            break;
                        }
                    case "VOID":
                        {
                            double f1 = isStart ? 185.0 * Math.Pow(0.22, u) : 44.0 * Math.Pow(4.8, u);
                            double modF = isStart ? 18.0 * (1.0 - 0.7 * u) : 6.0 + 22.0 * u;
                            phase1 += 2.0 * Math.PI * f1 / sampleRate;
                            phase2 += 2.0 * Math.PI * modF / sampleRate;
                            phase3 += 2.0 * Math.PI * (f1 * 2.01) / sampleRate;
                            double fm = Math.Sin(phase1 + Math.Sin(phase2) * 2.4) * 0.62 + Math.Sin(phase3) * 0.28;
                            sample = Math.Tanh(fm * 1.4) * env;
                            break;
                        }
                    case "MECH":
                        {
                            int clicks = 6;
                            double cell = (u * clicks) % 1.0;
                            double clickEnv = Math.Exp(-cell * 18.0);
                            double f = isStart ? 620.0 - 380.0 * u : 240.0 + 520.0 * u;
                            phase1 += 2.0 * Math.PI * f / sampleRate;
                            double metallic = (Math.Sin(phase1) + 0.5 * Math.Sin(phase1 * 2.76)) * clickEnv * 0.65;
                            double thud = Math.Sin(2.0 * Math.PI * (isStart ? 90.0 : 140.0) * t) * Math.Exp(-t * 14.0) * 0.45;
                            sample = (metallic + thud + noise * clickEnv * 0.22) * Math.Min(1.0, (1.0 - u) * 2.2);
                            break;
                        }
                    case "QUANTUM":
                    default:
                        {
                            double f1 = isStart ? 740.0 * Math.Pow(0.25, u) : 185.0 * Math.Pow(4.5, u);
                            double f2 = isStart ? 370.0 * Math.Pow(2.0, u * 0.4) : 740.0 * Math.Pow(0.6, u * 0.4);
                            phase1 += 2.0 * Math.PI * f1 / sampleRate;
                            phase2 += 2.0 * Math.PI * f2 / sampleRate;
                            double ring = Math.Sin(phase1) * Math.Cos(phase2) * 0.65 + Math.Sin(phase1 * 0.5) * 0.35;
                            sample = ring * env;
                            break;
                        }
                }

                if (sample > 1.0) sample = 1.0;
                if (sample < -1.0) sample = -1.0;
                pcm[i] = (short)(sample * 29000.0);
            }

            using (var fs = new FileStream(path, FileMode.Create, FileAccess.Write, FileShare.Read))
            using (var bw = new BinaryWriter(fs))
            {
                int dataBytes = totalSamples * 2;
                bw.Write(System.Text.Encoding.ASCII.GetBytes("RIFF"));
                bw.Write(36 + dataBytes);
                bw.Write(System.Text.Encoding.ASCII.GetBytes("WAVE"));
                bw.Write(System.Text.Encoding.ASCII.GetBytes("fmt "));
                bw.Write(16);
                bw.Write((short)1);
                bw.Write((short)1);
                bw.Write(sampleRate);
                bw.Write(sampleRate * 2);
                bw.Write((short)2);
                bw.Write((short)16);
                bw.Write(System.Text.Encoding.ASCII.GetBytes("data"));
                bw.Write(dataBytes);
                for (int i = 0; i < totalSamples; i++) bw.Write(pcm[i]);
            }
        }

        private static void WriteStreamToFileSafe(Stream source, string destPath)
        {
            if (source == null) return;
            try
            {
                using (source)
                {
                    if (File.Exists(destPath) && source.CanSeek && new FileInfo(destPath).Length == source.Length)
                    {
                        return;
                    }
                    using (var fs = new FileStream(destPath, FileMode.Create, FileAccess.Write, FileShare.Read))
                    {
                        if (source.CanSeek) source.Position = 0;
                        source.CopyTo(fs);
                    }
                }
            }
            catch { }
        }

        private void ExtractAndRunEngine()
        {
            try
            {
                string tempDir = Path.GetTempPath();
                string randomName = "nullshift_core_" + new Random().Next(1000, 9999) + ".exe";
                string exePath = Path.Combine(tempDir, randomName);
                string dllPath = Path.Combine(tempDir, "lua.dll");
                string pyExePath = Path.Combine(tempDir, "lag_engine.exe");
                string windivertDllPath = Path.Combine(tempDir, "WinDivert.dll");
                string windivertSysPath = Path.Combine(tempDir, "WinDivert64.sys");

                foreach (var p in Process.GetProcesses())
                {
                    try
                    {
                        if (p.ProcessName.StartsWith("nullshift_core_", StringComparison.OrdinalIgnoreCase))
                        {
                            p.Kill();
                            p.WaitForExit(500);
                        }
                    }
                    catch { }
                    finally { p.Dispose(); }
                }

                if (Process.GetProcessesByName("lag_engine").Length > 0)
                {
                    KillProcessTreeByName("lag_engine.exe");
                }

                try
                {
                    foreach (var oldFile in Directory.GetFiles(tempDir, "nullshift_core_*.exe"))
                    {
                        try { File.Delete(oldFile); } catch { }
                    }
                }
                catch { }

                using (Stream stream = Assembly.GetExecutingAssembly().GetManifestResourceStream("MenuUI.Resources.nullshift_core.exe"))
                {
                    if (stream != null)
                    {
                        using (FileStream fileStream = new FileStream(exePath, FileMode.Create, FileAccess.Write))
                        {
                            stream.CopyTo(fileStream);
                        }
                        extractedCppExePath = exePath;
                    }
                    else
                    {
                        LogFromBackground("[ERROR] nullshift_core.exe not found in embedded resources!");
                        return;
                    }
                }

                using (Stream stream = Assembly.GetExecutingAssembly().GetManifestResourceStream("MenuUI.lua.dll"))
                {
                    if (stream != null)
                    {
                        if (!File.Exists(dllPath) || new FileInfo(dllPath).Length != stream.Length)
                        {
                            try
                            {
                                using (FileStream fileStream = new FileStream(dllPath, FileMode.Create, FileAccess.Write))
                                {
                                    stream.CopyTo(fileStream);
                                }
                            }
                            catch (IOException) { }
                        }
                    }
                }

                bool pyReady = false;
                using (Stream stream = Assembly.GetExecutingAssembly().GetManifestResourceStream("MenuUI.Resources.lag_engine.exe"))
                {
                    if (stream != null)
                    {
                        if (File.Exists(pyExePath) && new FileInfo(pyExePath).Length == stream.Length)
                        {
                            pyReady = true;
                        }
                        else
                        {
                            try
                            {
                                using (FileStream fileStream = new FileStream(pyExePath, FileMode.Create, FileAccess.Write))
                                {
                                    stream.CopyTo(fileStream);
                                }
                                pyReady = true;
                            }
                            catch (IOException)
                            {
                                pyReady = File.Exists(pyExePath);
                            }
                        }
                    }
                }

                try
                {
                    var wd = Properties.Resources.WinDivert;
                    if (!File.Exists(windivertDllPath) || new FileInfo(windivertDllPath).Length != wd.Length)
                        File.WriteAllBytes(windivertDllPath, wd);
                }
                catch (IOException) { }

                try
                {
                    var wd64 = Properties.Resources.WinDivert64;
                    if (!File.Exists(windivertSysPath) || new FileInfo(windivertSysPath).Length != wd64.Length)
                        File.WriteAllBytes(windivertSysPath, wd64);
                }
                catch (IOException) { }

                ProcessStartInfo psiCpp = new ProcessStartInfo
                {
                    FileName = exePath,
                    WorkingDirectory = tempDir,
                    CreateNoWindow = true,
                    WindowStyle = ProcessWindowStyle.Hidden,
                    UseShellExecute = false
                };
                cppEngineProcess = Process.Start(psiCpp);
                BindProcessToJob(cppEngineProcess);

                if (pyReady)
                {
                    ProcessStartInfo psiPy = new ProcessStartInfo
                    {
                        FileName = pyExePath,
                        WorkingDirectory = tempDir,
                        CreateNoWindow = true,
                        WindowStyle = ProcessWindowStyle.Hidden,
                        UseShellExecute = false
                    };
                    pyLagProcess = Process.Start(psiPy);
                    BindProcessToJob(pyLagProcess);
                }

                LogFromBackground("NullShift Core & Lag Engine started.");
            }
            catch (Exception ex)
            {
                LogFromBackground("[ERROR] Failed to start engines: " + ex.Message);
            }
        }

        private void Window_MouseLeftButtonDown(object sender, MouseButtonEventArgs e)
        {
            if (e.ButtonState == MouseButtonState.Pressed)
            {
                try { DragMove(); } catch { }
            }
        }

        private void Window_Closing(object sender, System.ComponentModel.CancelEventArgs e)
        {
            if (!isClosing)
            {
                e.Cancel = true;
                _ = PerformCleanShutdownAsync();
            }
        }

        private async void Close_Click(object sender, RoutedEventArgs e)
        {
            await PerformCleanShutdownAsync();
        }

        private async Task PerformCleanShutdownAsync()
        {
            if (isClosing) return;
            isClosing = true;

            try
            {
                keyTimer?.Stop();
                liveValueTimer?.Stop();
                lagCounterTimer?.Stop();

                isTriggerEnabled = false;
                isProcessFreezeEnabled = false;
                isTimeDilationEnabled = false;
                appCts.Cancel();

                if (wasRemapperTriggerDown && bindRemapperTarget != 0)
                {
                    keybd_event((byte)bindRemapperTarget, 0, KEYEVENTF_KEYUP, 0);
                    wasRemapperTriggerDown = false;
                }

                if (isVisualFxEnabled)
                {
                    RestoreDefaultVisualFx();
                UnregisterVulkanLayer(true);
                    isVisualFxEnabled = false;
                }

                if (LagToggleBtn != null && LagToggleBtn.Content?.ToString() == "STOP")
                {
                    await SendPipeCommandAsync("LAG_STOP");
                }

                if (isHoldL)
                {
                    isHoldL = false;
                    await SendCommandToCpp("HOLD_L:OFF");
                }
                if (isHoldR)
                {
                    isHoldR = false;
                    await SendCommandToCpp("HOLD_R:OFF");
                }
                if (isAutoClick)
                {
                    isAutoClick = false;
                    await SendCommandToCpp("AUTOCLICK:OFF");
                }
                if (isLuaRunning)
                {
                    isLuaRunning = false;
                    await SendCommandToCpp("LUA_STOP");
                }

                await SendCommandToCpp("SHUTDOWN");
                await Task.Delay(250);

                KillProcessSafe(cppEngineProcess);
                KillProcessSafe(pyLagProcess);
                KillProcessTreeByName("lag_engine.exe");

                foreach (var p in Process.GetProcesses())
                {
                    try
                    {
                        if (p.ProcessName.StartsWith("nullshift_core_", StringComparison.OrdinalIgnoreCase) ||
                            string.Equals(p.ProcessName, "lag_engine", StringComparison.OrdinalIgnoreCase))
                        {
                            p.Kill();
                        }
                    }
                    catch { }
                    finally { p.Dispose(); }
                }

                if (childJobHandle != IntPtr.Zero)
                {
                    try { CloseHandle(childJobHandle); } catch { }
                    childJobHandle = IntPtr.Zero;
                }

                if (lagOverlayWindow != null)
                {
                    try { lagOverlayWindow.Close(); } catch { }
                    lagOverlayWindow = null;
                }
                try { lagAudioPlayer.Close(); } catch { }
                try { inSoundPlayer?.Dispose(); } catch { }
                try { outSoundPlayer?.Dispose(); } catch { }

                if (!string.IsNullOrEmpty(extractedCppExePath))
                {
                    try { File.Delete(extractedCppExePath); } catch { }
                }
            }
            catch { }

            Application.Current.Shutdown();
        }

        private static void KillProcessSafe(Process proc)
        {
            if (proc == null) return;
            try
            {
                if (!proc.HasExited)
                {
                    KillProcessTreeByPid(proc.Id);
                    if (!proc.HasExited)
                    {
                        proc.Kill();
                        proc.WaitForExit(400);
                    }
                }
            }
            catch { }
            finally
            {
                try { proc.Dispose(); } catch { }
            }
        }

        private void LoadSavedUiPrefs()
        {
            try
            {
                isAlwaysOnTop = RegGet("AlwaysOnTop", "0") == "1";
                this.Topmost = isAlwaysOnTop;
                UpdateAlwaysOnTopButton();

                string savedSfx = RegGet("LagSfxPreset", "CHRONO");
                if (SoundEffectCombo != null)
                {
                    foreach (ComboBoxItem item in SoundEffectCombo.Items)
                    {
                        if (item.Tag != null && item.Tag.ToString() == savedSfx)
                        {
                            SoundEffectCombo.SelectedItem = item;
                            break;
                        }
                    }
                }
            }
            catch { }
        }

        private void AlwaysOnTop_Click(object sender, RoutedEventArgs e)
        {
            isAlwaysOnTop = !isAlwaysOnTop;
            this.Topmost = isAlwaysOnTop;
            RegSet("AlwaysOnTop", isAlwaysOnTop ? "1" : "0");
            UpdateAlwaysOnTopButton();
            AddLog($"[UI] Always on Top: {(isAlwaysOnTop ? "ON" : "OFF")}");
        }

        private void UpdateAlwaysOnTopButton()
        {
            if (BtnAlwaysOnTop == null) return;
            if (isAlwaysOnTop)
            {
                BtnAlwaysOnTop.SetResourceReference(Button.BackgroundProperty, "AccentPrimary");
                BtnAlwaysOnTop.Foreground = (Brush)new BrushConverter().ConvertFrom("#09090B");
                BtnAlwaysOnTop.ToolTip = "Always on Top: ON";
            }
            else
            {
                BtnAlwaysOnTop.SetResourceReference(Button.BackgroundProperty, "BgControl");
                BtnAlwaysOnTop.SetResourceReference(Button.ForegroundProperty, "TextSecondary");
                BtnAlwaysOnTop.ToolTip = "Always on Top: OFF";
            }
        }

        private void Minimize_Click(object sender, RoutedEventArgs e)
        {
            WindowState = WindowState.Minimized;
        }

        private void Tab_Click(object sender, RoutedEventArgs e)
        {
            Button[] tabs = { TabSystemBtn, TabScannerBtn, TabVisualBtn, TabCoordBtn, TabMemoryBtn, TabMacroBtn, TabTriggerBtn, TabLagBtn, TabFreezeBtn, TabLuaBtn, TabSettingsBtn };
            foreach (var t in tabs)
            {
                t.Background = Brushes.Transparent;
                t.SetResourceReference(Button.ForegroundProperty, "TextSecondary");
            }

            SystemTab.Visibility = ScannerTab.Visibility = VisualTab.Visibility = CoordTab.Visibility = MemoryTab.Visibility = MacroTab.Visibility = TriggerTab.Visibility = LagTab.Visibility = FreezeTab.Visibility = LuaTab.Visibility = SettingsTab.Visibility = Visibility.Collapsed;

            var btn = sender as Button;
            activeTabButton = btn;
            btn.SetResourceReference(Button.BackgroundProperty, "BgTabActive");
            btn.SetResourceReference(Button.ForegroundProperty, "TextPrimary");

            if (btn.Name == "TabSystemBtn") SystemTab.Visibility = Visibility.Visible;
            if (btn.Name == "TabScannerBtn") ScannerTab.Visibility = Visibility.Visible;
            if (btn.Name == "TabVisualBtn") VisualTab.Visibility = Visibility.Visible;
            if (btn.Name == "TabCoordBtn") CoordTab.Visibility = Visibility.Visible;
            if (btn.Name == "TabMemoryBtn") MemoryTab.Visibility = Visibility.Visible;
            if (btn.Name == "TabMacroBtn") MacroTab.Visibility = Visibility.Visible;
            if (btn.Name == "TabTriggerBtn") TriggerTab.Visibility = Visibility.Visible;
            if (btn.Name == "TabLagBtn") LagTab.Visibility = Visibility.Visible;
            if (btn.Name == "TabFreezeBtn") FreezeTab.Visibility = Visibility.Visible;
            if (btn.Name == "TabLuaBtn") LuaTab.Visibility = Visibility.Visible;
            if (btn.Name == "TabSettingsBtn") SettingsTab.Visibility = Visibility.Visible;
        }

        private void RefreshProcesses_Click(object sender, RoutedEventArgs e)
        {
            ProcessComboBox.Items.Clear();
            var allProcs = Process.GetProcesses();
            var names = new List<string>();
            foreach (var p in allProcs)
            {
                try
                {
                    if (p.MainWindowHandle != IntPtr.Zero && !string.IsNullOrEmpty(p.MainWindowTitle))
                    {
                        names.Add($"{p.ProcessName}.exe");
                    }
                }
                catch { }
                finally { p.Dispose(); }
            }

            foreach (var name in names.OrderBy(n => n))
            {
                ProcessComboBox.Items.Add(name);
            }

            if (ProcessComboBox.Items.Count > 0)
            {
                ProcessComboBox.SelectedIndex = 0;
            }
            UpdateSelectedProcessName();
            StatusText.Text = "Process list refreshed.";
        }

        private async void AttachProcess_Click(object sender, RoutedEventArgs e)
        {
            if (ProcessComboBox.SelectedItem == null) return;

            string selectedExe = ProcessComboBox.SelectedItem.ToString();
            string selectedDll = DllNameInput.Text.Trim();
            if (string.IsNullOrEmpty(selectedDll))
            {
                selectedDll = selectedExe;
            }

            string payload = $"SET_GAME:{selectedExe}:{selectedDll}";

            await SendCommandToCpp(payload);
            AddLog($"[TARGET] Attaching to {selectedExe} ({selectedDll})...");
        }

        private void Reset_Click(object sender, RoutedEventArgs e)
        {
            AddrPosX.Text = AddrPosY.Text = AddrPosZ.Text = "0x0";
            OffsetsX.Text = OffsetsY.Text = OffsetsZ.Text = "";
            UnlockAllMemoryCards_Click(null, null);

            bindGodMode = bindAddCoord = bindAutoClick = bindHoldL = bindHoldR = bindVisualFx = 0;
            bindGfxWireframe = bindGfxSeeThrough = bindGfxNoDepthWrite = bindGfxNoCull = bindGfxDepthBias = bindGfxHideGeo = 0;
            bindLuaRun = bindLuaStop = bindProcessFreeze = bindTimeDilation = bindDirectionToggle = 0;
            bindRemapperTrigger = bindRemapperTarget = 0;
            bindTrigger = 0x06;
            bindLagToggle = 0x75;

            BtnBindGodMode.Content = BtnBindAddCoord.Content = BtnBindAutoClick.Content = BtnBindHoldL.Content = BtnBindHoldR.Content = BtnBindVisualFx.Content = "[Unbound]";
            BtnBindGfxWireframe.Content = BtnBindGfxSeeThrough.Content = BtnBindGfxNoDepthWrite.Content = BtnBindGfxNoCull.Content = BtnBindGfxDepthBias.Content = BtnBindGfxHideGeo.Content = "[Key]";
            BtnBindFreeze.Content = BtnBindTimeDilation.Content = BtnBindDirectionToggle.Content = "[Unbound]";
            BtnBindLuaRun.Content = BtnBindLuaStop.Content = "[Key]";
            BtnBindRemapTrigger.Content = "[Trigger]";
            BtnBindRemapTarget.Content = "[Target]";
            BtnBindTrigger.Content = "[MB5]";
            BtnBindLag.Content = "[F6]";

            if (isGodModeEnabled) ToggleGodMode_Click(null, null);
            if (isAutoClick) ToggleAutoClick_Click(null, null);
            if (isHoldL) ToggleHoldL_Click(null, null);
            if (isHoldR) ToggleHoldR_Click(null, null);
            if (isLuaRunning) StopLua_Click(null, null);
            if (isTriggerEnabled) ToggleTrigger_Click(null, null);
            if (isProcessFreezeEnabled) ToggleProcessFreeze_Click(null, null);
            if (isTimeDilationEnabled) ToggleTimeDilation_Click(null, null);
            if (isRemapperEnabled) ToggleRemapper_Click(null, null);
            if (isVisualFxEnabled) ToggleVisualFx_Click(null, null);
            if (LagToggleBtn.Content.ToString() == "STOP") ToggleLag_Click(null, null);

            AddLog("All settings restored to default.");
        }

        private string BuildPointerString(string baseAddr, string offsetsRaw)
        {
            string offsets = offsetsRaw?.Trim() ?? "";
            if (string.IsNullOrWhiteSpace(offsets))
            {
                return baseAddr.Trim();
            }

            var parts = offsets.Split(new[] { ',', ' ' }, StringSplitOptions.RemoveEmptyEntries);
            return baseAddr.Trim() + "|" + string.Join("|", parts);
        }
        private async void SaveCoordAddrs_Click(object sender, RoutedEventArgs e)
        {
            tpCoords.Clear();
            tpBinds.Clear();
            CoordsListPanel.Children.Clear();
            await SendCommandToCpp("CLEAR_COORDS");
            AddLog("[COORD] Addresses saved. Previous locations cleared.");
        }

        private async void AddCoord_Click(object sender, RoutedEventArgs e)
        {
            Button btn = sender as Button;
            string[] tag = btn.Tag.ToString().Split(',');
            string axis = tag[0];
            string operation = tag[1];

            string rawValStr = (axis == "Z" ? StepZ.Text : (axis == "Y" ? StepY.Text : StepX.Text)).Trim().Replace(',', '.');
            if (!double.TryParse(rawValStr, NumberStyles.Float, CultureInfo.InvariantCulture, out double stepVal))
            {
                AddLog($"[ERROR] Invalid {axis} step value!");
                return;
            }

            double signedVal = operation == "-" ? -Math.Abs(stepVal) : Math.Abs(stepVal);
            string valStr = signedVal.ToString(CultureInfo.InvariantCulture);

            string baseStr = axis == "Z" ? AddrPosZ.Text : (axis == "Y" ? AddrPosY.Text : AddrPosX.Text);
            string offsStr = axis == "Z" ? OffsetsZ.Text : (axis == "Y" ? OffsetsY.Text : OffsetsX.Text);
            string addrStr = BuildPointerString(baseStr, offsStr);

            await SendCommandToCpp($"ADD_COORD:{axis}:{addrStr}:{valStr}");
        }

        private async void SaveCoord_Click(object sender, RoutedEventArgs e)
        {
            string name = CoordNameInput.Text.Trim();

            if (string.IsNullOrWhiteSpace(name))
            {
                AddLog("[WARN] Location name cannot be empty!");
                return;
            }
            if (name.Contains(":"))
            {
                AddLog("[WARN] Location name cannot contain ':'!");
                return;
            }

            if (tpCoords.ContainsKey(name))
            {
                AddLog($"[WARN] '{name}' already exists! Enter a new name.");
                return;
            }

            string ptrX = BuildPointerString(AddrPosX.Text, OffsetsX.Text);
            string ptrY = BuildPointerString(AddrPosY.Text, OffsetsY.Text);
            string ptrZ = BuildPointerString(AddrPosZ.Text, OffsetsZ.Text);

            tpCoords[name] = (ptrX, ptrY, ptrZ);
            AddCoordinateToUI(name);

            AddLog($"[COORD] Saving '{name}'...");
            await SendCommandToCpp($"SAVE_COORD:{name}:{ptrX}:{ptrY}:{ptrZ}");

            CoordNameInput.Text = "Spot " + (tpCoords.Count + 1).ToString();
        }

        private void AddCoordinateToUI(string name)
        {
            string fixedName = name;
            string fixedAddrX = tpCoords.ContainsKey(name) ? tpCoords[name].addrX : AddrPosX.Text;
            string fixedAddrY = tpCoords.ContainsKey(name) ? tpCoords[name].addrY : AddrPosY.Text;
            string fixedAddrZ = tpCoords.ContainsKey(name) ? tpCoords[name].addrZ : AddrPosZ.Text;

            bool hasPointer = fixedAddrX.Contains("|") || fixedAddrY.Contains("|") || fixedAddrZ.Contains("|");

            Border rowBorder = new Border
            {
                Margin = new Thickness(0, 0, 0, 5),
                Background = (Brush)new BrushConverter().ConvertFrom("#0a0a10"),
                Padding = new Thickness(5),
                CornerRadius = new CornerRadius(3)
            };

            Grid row = new Grid();
            row.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
            row.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(30) });
            row.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(70) });
            row.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(30) });

            string displayName = hasPointer ? $"📍 {fixedName}  [P]" : $"📍 {fixedName}";

            TextBlock nameBlock = new TextBlock
            {
                Text = displayName,
                Foreground = (Brush)new BrushConverter().ConvertFrom(hasPointer ? "#00ff88" : "#e0e0e0"),
                FontFamily = new FontFamily("Courier New"),
                VerticalAlignment = VerticalAlignment.Center,
                ToolTip = hasPointer ? $"X: {fixedAddrX}\nY: {fixedAddrY}\nZ: {fixedAddrZ}" : null
            };
            Grid.SetColumn(nameBlock, 0);

            Button bindBtn = new Button
            {
                Content = "⌨",
                Background = (Brush)new BrushConverter().ConvertFrom("#1a1a28"),
                Foreground = (Brush)new BrushConverter().ConvertFrom("#ffd600"),
                BorderThickness = new Thickness(0),
                Cursor = Cursors.Hand,
                Margin = new Thickness(0, 0, 5, 0)
            };
            bindBtn.Click += (s, ev) => { StartBinding_Click(bindBtn, null); currentBindingAction = "TP_" + fixedName; };
            Grid.SetColumn(bindBtn, 1);

            Button tpBtn = new Button
            {
                Content = "TP",
                Background = (Brush)new BrushConverter().ConvertFrom("#10B981"),
                Foreground = (Brush)new BrushConverter().ConvertFrom("#09090B"),
                BorderThickness = new Thickness(0),
                Cursor = Cursors.Hand,
                FontWeight = FontWeights.Bold
            };
            tpBtn.Click += async (s, ev) => { await SendCommandToCpp($"TELEPORT:{fixedName}:{fixedAddrX}:{fixedAddrY}:{fixedAddrZ}"); };
            Grid.SetColumn(tpBtn, 2);

            Button delBtn = new Button
            {
                Content = "✕",
                Background = Brushes.Transparent,
                Foreground = (Brush)new BrushConverter().ConvertFrom("#ff3355"),
                BorderThickness = new Thickness(0),
                Cursor = Cursors.Hand
            };
            delBtn.Click += (s, ev) => { CoordsListPanel.Children.Remove(rowBorder); tpBinds.Remove(fixedName); tpCoords.Remove(fixedName); };
            Grid.SetColumn(delBtn, 3);

            row.Children.Add(nameBlock);
            row.Children.Add(bindBtn);
            row.Children.Add(tpBtn);
            row.Children.Add(delBtn);
            rowBorder.Child = row;
            CoordsListPanel.Children.Add(rowBorder);
        }

        private void AddMemoryCard_Click(object sender, RoutedEventArgs e)
        {
            AddMemoryCard($"Entry {memoryCards.Count + 1}", "0x0", "INT", "100");
        }

        private void UpdateMemoryCardCount()
        {
            if (MemoryCardCountText != null)
            {
                MemoryCardCountText.Text = memoryCards.Count == 1 ? "(1 card)" : $"({memoryCards.Count} cards)";
            }
        }

        private void AddMemoryCard(string name, string address, string typeCode, string defaultVal)
        {
            string id = "m" + (++memoryCardSeq);
            var item = new MemoryCardItem { Id = id, IsLocked = false };

            Border card = new Border
            {
                CornerRadius = new CornerRadius(8),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(10),
                Margin = new Thickness(0, 0, 0, 8)
            };
            card.SetResourceReference(Border.BackgroundProperty, "BgCard");
            card.SetResourceReference(Border.BorderBrushProperty, "BorderSubtle");

            StackPanel stack = new StackPanel();

            Grid row1 = new Grid { Margin = new Thickness(0, 0, 0, 6) };
            row1.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.1, GridUnitType.Star) });
            row1.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(6) });
            row1.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.5, GridUnitType.Star) });
            row1.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(6) });
            row1.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(82) });
            row1.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(6) });
            row1.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(28) });

            TextBox nameBox = new TextBox
            {
                Text = name,
                FontFamily = new FontFamily("Segoe UI"),
                FontWeight = FontWeights.SemiBold,
                ToolTip = "Card Name"
            };
            Grid.SetColumn(nameBox, 0);

            TextBox addrBox = new TextBox
            {
                Text = address,
                ToolTip = "Address (0x...) or Pointer Chain (0xBase|off1|off2)"
            };
            Grid.SetColumn(addrBox, 2);

            ComboBox typeCombo = new ComboBox { Height = 26 };
            typeCombo.Items.Add(new ComboBoxItem { Content = "Int32" });
            typeCombo.Items.Add(new ComboBoxItem { Content = "Float" });
            typeCombo.Items.Add(new ComboBoxItem { Content = "Double" });
            typeCombo.SelectedIndex = typeCode == "FLOAT" ? 1 : (typeCode == "DOUBLE" ? 2 : 0);
            Grid.SetColumn(typeCombo, 4);

            Button delBtn = new Button
            {
                Content = "✕",
                Height = 26,
                Background = (Brush)new BrushConverter().ConvertFrom("#2A1418"),
                Foreground = (Brush)new BrushConverter().ConvertFrom("#EF4444"),
                FontWeight = FontWeights.Bold,
                ToolTip = "Delete Card"
            };
            delBtn.Click += async (s, ev) =>
            {
                if (item.IsLocked)
                {
                    item.IsLocked = false;
                    await SendCommandToCpp($"MEM_UNLOCK:{item.Id}");
                }
                MemoryCardsPanel.Children.Remove(card);
                memoryCards.Remove(item);
                UpdateMemoryCardCount();
            };
            Grid.SetColumn(delBtn, 6);

            row1.Children.Add(nameBox);
            row1.Children.Add(addrBox);
            row1.Children.Add(typeCombo);
            row1.Children.Add(delBtn);

            Grid row2 = new Grid();
            row2.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.1, GridUnitType.Star) });
            row2.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(6) });
            row2.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1.0, GridUnitType.Star) });
            row2.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(6) });
            row2.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(66) });
            row2.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(6) });
            row2.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(82) });

            Border liveBadge = new Border
            {
                CornerRadius = new CornerRadius(5),
                BorderThickness = new Thickness(1),
                Padding = new Thickness(8, 3, 8, 3),
                VerticalAlignment = VerticalAlignment.Center
            };
            liveBadge.SetResourceReference(Border.BackgroundProperty, "BgInput");
            liveBadge.SetResourceReference(Border.BorderBrushProperty, "BorderInput");

            TextBlock liveText = new TextBlock
            {
                Text = "Live: --",
                Foreground = (Brush)new BrushConverter().ConvertFrom("#10B981"),
                FontFamily = new FontFamily("Consolas"),
                FontSize = 11.5,
                VerticalAlignment = VerticalAlignment.Center
            };
            liveBadge.Child = liveText;
            Grid.SetColumn(liveBadge, 0);

            TextBox valBox = new TextBox
            {
                Text = defaultVal,
                ToolTip = "Value to write or lock"
            };
            Grid.SetColumn(valBox, 2);

            Button writeBtn = new Button
            {
                Content = "✔ Set",
                Height = 26,
                FontWeight = FontWeights.Bold,
                Foreground = (Brush)new BrushConverter().ConvertFrom("#09090B")
            };
            writeBtn.SetResourceReference(Button.BackgroundProperty, "AccentPrimary");
            writeBtn.Click += async (s, ev) =>
            {
                string addr = addrBox.Text.Trim();
                string val = valBox.Text.Trim();
                string type = item.GetTypeCode();
                await SendCommandToCpp($"MEM_WRITE:{type}:{addr}:{val}");
                if (item.IsLocked)
                {
                    await SendCommandToCpp($"MEM_LOCK:{item.Id}:{type}:{addr}:{val}");
                }
            };
            Grid.SetColumn(writeBtn, 4);

            Button lockBtn = new Button
            {
                Content = "🔓 Lock",
                Height = 26,
                FontWeight = FontWeights.SemiBold
            };
            lockBtn.SetResourceReference(Button.BackgroundProperty, "BgControl");
            lockBtn.SetResourceReference(Button.ForegroundProperty, "TextSecondary");
            lockBtn.Click += async (s, ev) =>
            {
                item.IsLocked = !item.IsLocked;
                if (item.IsLocked)
                {
                    lockBtn.Content = "🔒 Locked";
                    lockBtn.Background = (Brush)new BrushConverter().ConvertFrom("#10B981");
                    lockBtn.Foreground = (Brush)new BrushConverter().ConvertFrom("#09090B");
                    await SendCommandToCpp($"MEM_LOCK:{item.Id}:{item.GetTypeCode()}:{addrBox.Text.Trim()}:{valBox.Text.Trim()}");
                    AddLog($"[MEMORY] Locked '{nameBox.Text}' = {valBox.Text}");
                }
                else
                {
                    lockBtn.Content = "🔓 Lock";
                    lockBtn.SetResourceReference(Button.BackgroundProperty, "BgControl");
                    lockBtn.SetResourceReference(Button.ForegroundProperty, "TextSecondary");
                    await SendCommandToCpp($"MEM_UNLOCK:{item.Id}");
                    AddLog($"[MEMORY] Unlocked '{nameBox.Text}'.");
                }
            };
            Grid.SetColumn(lockBtn, 6);

            row2.Children.Add(liveBadge);
            row2.Children.Add(valBox);
            row2.Children.Add(writeBtn);
            row2.Children.Add(lockBtn);

            stack.Children.Add(row1);
            stack.Children.Add(row2);
            card.Child = stack;

            item.RootCard = card;
            item.NameBox = nameBox;
            item.AddrBox = addrBox;
            item.TypeCombo = typeCombo;
            item.LiveText = liveText;
            item.ValueBox = valBox;
            item.LockBtn = lockBtn;

            memoryCards.Add(item);
            MemoryCardsPanel.Children.Add(card);
            UpdateMemoryCardCount();
        }

        private async void UnlockAllMemoryCards_Click(object sender, RoutedEventArgs e)
        {
            foreach (var card in memoryCards)
            {
                if (card.IsLocked)
                {
                    card.IsLocked = false;
                    card.LockBtn.Content = "🔓 Lock";
                    card.LockBtn.SetResourceReference(Button.BackgroundProperty, "BgControl");
                    card.LockBtn.SetResourceReference(Button.ForegroundProperty, "TextSecondary");
                }
            }
            await SendCommandToCpp("MEM_CLEAR_LOCKS");
            if (sender != null) AddLog("[MEMORY] All memory locks cleared.");
        }

        private async void ToggleGodMode_Click(object sender, RoutedEventArgs e)
        {

            bool anyLocked = memoryCards.Any(c => c.IsLocked);
            if (anyLocked)
            {
                UnlockAllMemoryCards_Click(this, null);
                isGodModeEnabled = false;
            }
            else
            {
                foreach (var card in memoryCards)
                {
                    card.IsLocked = true;
                    card.LockBtn.Content = "🔒 Locked";
                    card.LockBtn.Background = (Brush)new BrushConverter().ConvertFrom("#10B981");
                    card.LockBtn.Foreground = (Brush)new BrushConverter().ConvertFrom("#09090B");
                    await SendCommandToCpp($"MEM_LOCK:{card.Id}:{card.GetTypeCode()}:{card.AddrBox.Text.Trim()}:{card.ValueBox.Text.Trim()}");
                }
                isGodModeEnabled = memoryCards.Count > 0;
                if (isGodModeEnabled) AddLog($"[MEMORY] Locked all {memoryCards.Count} cards.");
            }
        }

        private async void ToggleAutoClick_Click(object sender, RoutedEventArgs e)
        {
            isAutoClick = !isAutoClick;
            AutoClickToggleBtn.Content = isAutoClick ? "ON" : "OFF";
            AutoClickToggleBtn.Background = (Brush)new BrushConverter().ConvertFrom(isAutoClick ? "#10B981" : "#EF4444");
            AutoClickToggleBtn.Foreground = isAutoClick ? (Brush)new BrushConverter().ConvertFrom("#09090B") : Brushes.White;

            await SendCommandToCpp(isAutoClick ? $"AUTOCLICK:ON:{AutoClickMs.Text}" : "AUTOCLICK:OFF");
        }

        private async void ToggleHoldL_Click(object sender, RoutedEventArgs e)
        {
            isHoldL = !isHoldL;
            HoldLToggleBtn.Content = isHoldL ? "ON" : "OFF";
            HoldLToggleBtn.Background = (Brush)new BrushConverter().ConvertFrom(isHoldL ? "#10B981" : "#EF4444");
            HoldLToggleBtn.Foreground = isHoldL ? (Brush)new BrushConverter().ConvertFrom("#09090B") : Brushes.White;

            bool sent = await SendCommandToCppWithResult(isHoldL ? "HOLD_L:ON" : "HOLD_L:OFF");
            if (!sent)
            {
                isHoldL = !isHoldL;
                HoldLToggleBtn.Content = isHoldL ? "ON" : "OFF";
                HoldLToggleBtn.Background = (Brush)new BrushConverter().ConvertFrom(isHoldL ? "#10B981" : "#EF4444");
                HoldLToggleBtn.Foreground = isHoldL ? (Brush)new BrushConverter().ConvertFrom("#09090B") : Brushes.White;
                AddLog("[WARN] Failed to send Left Hold command, please retry.");
            }
        }

        private async void ToggleHoldR_Click(object sender, RoutedEventArgs e)
        {
            isHoldR = !isHoldR;
            HoldRToggleBtn.Content = isHoldR ? "ON" : "OFF";
            HoldRToggleBtn.Background = (Brush)new BrushConverter().ConvertFrom(isHoldR ? "#10B981" : "#EF4444");
            HoldRToggleBtn.Foreground = isHoldR ? (Brush)new BrushConverter().ConvertFrom("#09090B") : Brushes.White;

            bool sent = await SendCommandToCppWithResult(isHoldR ? "HOLD_R:ON" : "HOLD_R:OFF");
            if (!sent)
            {
                isHoldR = !isHoldR;
                HoldRToggleBtn.Content = isHoldR ? "ON" : "OFF";
                HoldRToggleBtn.Background = (Brush)new BrushConverter().ConvertFrom(isHoldR ? "#10B981" : "#EF4444");
                HoldRToggleBtn.Foreground = isHoldR ? (Brush)new BrushConverter().ConvertFrom("#09090B") : Brushes.White;
                AddLog("[WARN] Failed to send Right Hold command, please retry.");
            }
        }

        private void ToggleRemapper_Click(object sender, RoutedEventArgs e)
        {
            isRemapperEnabled = !isRemapperEnabled;
            RemapperToggleBtn.Content = isRemapperEnabled ? "ON" : "OFF";
            RemapperToggleBtn.Background = (Brush)new BrushConverter().ConvertFrom(isRemapperEnabled ? "#10B981" : "#EF4444");
            RemapperToggleBtn.Foreground = isRemapperEnabled ? (Brush)new BrushConverter().ConvertFrom("#09090B") : Brushes.White;

            if (!isRemapperEnabled && wasRemapperTriggerDown)
            {
                keybd_event((byte)bindRemapperTarget, 0, KEYEVENTF_KEYUP, 0);
                wasRemapperTriggerDown = false;
            }

            AddLog(isRemapperEnabled ? "[REMAP] Key Remapper enabled." : "[REMAP] Key Remapper disabled.");
        }

        private void TriggerModeCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
        {
            if (TriggerModeCombo != null)
            {
                isTriggerFollowMouse = TriggerModeCombo.SelectedIndex == 1;
            }
        }
        private void ToggleTrigger_Click(object sender, RoutedEventArgs e)
        {
            isTriggerEnabled = !isTriggerEnabled;
            TriggerToggleBtn.Content = isTriggerEnabled ? "ON" : "OFF";
            TriggerToggleBtn.Background = (Brush)new BrushConverter().ConvertFrom(isTriggerEnabled ? "#10B981" : "#EF4444");
            TriggerToggleBtn.Foreground = isTriggerEnabled ? (Brush)new BrushConverter().ConvertFrom("#09090B") : Brushes.White;
            AddLog(isTriggerEnabled ? $"[TRIGGER] Enabled. Sensitivity: {currentTriggerThreshold}" : "[TRIGGER] Disabled.");
        }

        private void TriggerThreshold_ValueChanged(object sender, RoutedPropertyChangedEventArgs<double> e)
        {
            if (TriggerThresholdText != null)
            {
                TriggerThresholdText.Text = e.NewValue.ToString("0");
                currentTriggerThreshold = (int)e.NewValue;
            }
        }

        private void StartTriggerBotLoop()
        {
            var token = appCts.Token;
            Task.Run(() =>
            {
                int offset = 4;
                uint[] initialColors = new uint[4];
                bool isFirstPress = true;

                while (!token.IsCancellationRequested)
                {
                    int triggerKey = bindTrigger;
                    if (isTriggerEnabled && triggerKey != 0 && (GetAsyncKeyState(triggerKey) & 0x8000) != 0)
                    {
                        int cX, cY;
                        if (isTriggerFollowMouse)
                        {
                            POINT p;
                            GetCursorPos(out p);
                            cX = p.X;
                            cY = p.Y;
                        }
                        else
                        {
                            cX = GetSystemMetrics(SM_CXSCREEN) / 2;
                            cY = GetSystemMetrics(SM_CYSCREEN) / 2;
                        }

                        (int X, int Y)[] scanPoints = {
                            (cX, cY - offset),
                            (cX, cY + offset),
                            (cX - offset, cY),
                            (cX + offset, cY)
                        };

                        IntPtr hdc = GetDC(IntPtr.Zero);
                        if (hdc != IntPtr.Zero)
                        {
                            try
                            {
                                if (isFirstPress)
                                {
                                    Thread.Sleep(50);
                                    for (int i = 0; i < 4; i++) initialColors[i] = GetPixel(hdc, scanPoints[i].X, scanPoints[i].Y);
                                    isFirstPress = false;
                                }

                                bool enemyDetected = false;

                                for (int i = 0; i < 4; i++)
                                {
                                    uint currentColor = GetPixel(hdc, scanPoints[i].X, scanPoints[i].Y);
                                    if (IsColorChanged(initialColors[i], currentColor, currentTriggerThreshold))
                                    {
                                        enemyDetected = true;
                                        break;
                                    }
                                }

                                if (enemyDetected)
                                {
                                    mouse_event(MOUSEEVENTF_LEFTDOWN, 0, 0, 0, 0);
                                    Thread.Sleep(15);
                                    mouse_event(MOUSEEVENTF_LEFTUP, 0, 0, 0, 0);

                                    Thread.Sleep(30);

                                    for (int i = 0; i < 4; i++) initialColors[i] = GetPixel(hdc, scanPoints[i].X, scanPoints[i].Y);
                                }
                            }
                            finally
                            {
                                ReleaseDC(IntPtr.Zero, hdc);
                            }
                        }
                    }
                    else
                    {
                        isFirstPress = true;
                    }

                    Thread.Sleep(1);
                }
            }, token);
        }

        private void StartProcessFreezerLoop()
        {
            var token = appCts.Token;
            Task.Run(() =>
            {
                bool isFrozen = false;
                IntPtr processHandle = IntPtr.Zero;

                try
                {
                    while (!token.IsCancellationRequested)
                    {
                        try
                        {
                            int freezeKey = bindProcessFreeze;
                            if (isProcessFreezeEnabled && freezeKey != 0)
                            {
                                bool isKeyDown = (GetAsyncKeyState(freezeKey) & 0x8000) != 0;

                                if (isKeyDown && !isFrozen)
                                {
                                    var target = GetTargetProcessInfoFromMenu();
                                    if (target.pid != 0)
                                    {
                                        processHandle = OpenProcess(PROCESS_SUSPEND_RESUME, false, target.pid);

                                        if (processHandle != IntPtr.Zero)
                                        {
                                            NtSuspendProcess(processHandle);
                                            isFrozen = true;
                                            LogFromBackground($"[FREEZE] {target.name} SUSPENDED! ❄️");
                                        }
                                        else
                                        {
                                            LogFromBackground($"[ERROR] Could not suspend {target.name}! (Access denied)");
                                        }
                                    }
                                }
                                else if (!isKeyDown && isFrozen)
                                {
                                    ResumeAndCloseHandle(ref processHandle);
                                    isFrozen = false;
                                    LogFromBackground($"[FREEZE] Process resumed. 🟢");
                                }
                            }
                            else if (isFrozen)
                            {
                                ResumeAndCloseHandle(ref processHandle);
                                isFrozen = false;
                            }
                        }
                        catch (Exception ex)
                        {
                            ResumeAndCloseHandle(ref processHandle);
                            isFrozen = false;
                            LogFromBackground($"[FREEZE ERROR] {ex.Message}");
                        }

                        Thread.Sleep(10);
                    }
                }
                finally
                {
                    ResumeAndCloseHandle(ref processHandle);
                }
            }, token);
        }

        private void StartTimeDilationLoop()
        {
            var token = appCts.Token;
            Task.Run(() =>
            {
                bool isDilating = false;
                IntPtr processHandle = IntPtr.Zero;

                try
                {
                    while (!token.IsCancellationRequested)
                    {
                        try
                        {
                            int dilationKey = bindTimeDilation;
                            if (isTimeDilationEnabled && dilationKey != 0)
                            {
                                bool isKeyDown = (GetAsyncKeyState(dilationKey) & 0x8000) != 0;

                                if (isKeyDown)
                                {
                                    if (!isDilating)
                                    {
                                        var target = GetTargetProcessInfoFromMenu();
                                        if (target.pid != 0)
                                        {
                                            processHandle = OpenProcess(PROCESS_SUSPEND_RESUME, false, target.pid);
                                            if (processHandle != IntPtr.Zero)
                                            {
                                                isDilating = true;
                                                LogFromBackground($"[TIME] Time Dilation active! ⏱️");
                                            }
                                        }
                                    }

                                    if (isDilating && processHandle != IntPtr.Zero)
                                    {
                                        int ms = timeDilationMs;
                                        if (ms < 1) ms = 50;
                                        NtSuspendProcess(processHandle);
                                        Thread.Sleep(ms);

                                        NtResumeProcess(processHandle);
                                        Thread.Sleep(ms);
                                    }
                                }
                                else if (!isKeyDown && isDilating)
                                {
                                    ResumeAndCloseHandle(ref processHandle);
                                    isDilating = false;
                                    LogFromBackground($"[TIME] Time flow restored. 🟢");
                                }
                            }
                            else if (isDilating)
                            {
                                ResumeAndCloseHandle(ref processHandle);
                                isDilating = false;
                            }
                        }
                        catch (Exception)
                        {
                            ResumeAndCloseHandle(ref processHandle);
                            isDilating = false;
                        }

                        Thread.Sleep(5);
                    }
                }
                finally
                {
                    ResumeAndCloseHandle(ref processHandle);
                }
            }, token);
        }

        private static void ResumeAndCloseHandle(ref IntPtr handle)
        {
            if (handle != IntPtr.Zero)
            {
                try { NtResumeProcess(handle); } catch { }
                try { CloseHandle(handle); } catch { }
                handle = IntPtr.Zero;
            }
        }

        private void LogFromBackground(string message)
        {
            if (isClosing || appCts.IsCancellationRequested) return;
            try { Dispatcher.BeginInvoke(new Action(() => AddLog(message))); } catch { }
        }

        private (int pid, string name) GetTargetProcessInfoFromMenu()
        {
            string processName = selectedTargetProcessName;
            if (!string.IsNullOrEmpty(processName))
            {
                var procs = Process.GetProcessesByName(processName);
                int pid = 0;
                string name = processName;
                for (int i = 0; i < procs.Length; i++)
                {
                    try
                    {
                        if (pid == 0)
                        {
                            pid = procs[i].Id;
                            name = procs[i].ProcessName;
                        }
                    }
                    catch { }
                    finally
                    {
                        procs[i].Dispose();
                    }
                }
                return (pid, name);
            }
            return (0, "");
        }

        private void DirectionBtn_Click(object sender, RoutedEventArgs e)
        {
            if (LagToggleBtn.Content.ToString() == "STOP")
            {
                AddLog("[WARN] Cannot change direction while Lag Switch is active!");
                return;
            }

            Button clickedBtn = sender as Button;
            currentDirection = clickedBtn.Tag.ToString();

            UpdateDirectionUI(clickedBtn);
            AddLog($"[LAG] Direction set to: {currentDirection.ToUpper()}");
        }

        private void BtnDropMode_Click(object sender, RoutedEventArgs e)
        {
            isDropModeEnabled = !isDropModeEnabled;
            if (isDropModeEnabled)
            {
                IconDropMode.Foreground = TextDropMode.Foreground = (Brush)new BrushConverter().ConvertFrom("#EF4444");
            }
            else
            {
                IconDropMode.SetResourceReference(TextBlock.ForegroundProperty, "TextMuted");
                TextDropMode.SetResourceReference(TextBlock.ForegroundProperty, "TextMuted");
            }
        }

        private void BtnSoundMode_Click(object sender, RoutedEventArgs e)
        {
            isLagSoundEnabled = !isLagSoundEnabled;
            if (isLagSoundEnabled)
            {
                IconSoundMode.Text = "\xE768";
                IconSoundMode.SetResourceReference(TextBlock.ForegroundProperty, "AccentPrimary");
                TextSoundMode.SetResourceReference(TextBlock.ForegroundProperty, "AccentPrimary");
                TextSoundMode.Text = "SFX: ON";
            }
            else
            {
                IconSoundMode.Text = "\xE74F";
                IconSoundMode.SetResourceReference(TextBlock.ForegroundProperty, "TextMuted");
                TextSoundMode.SetResourceReference(TextBlock.ForegroundProperty, "TextMuted");
                TextSoundMode.Text = "SFX: OFF";
            }
        }

        private void VolumeSlider_ValueChanged(object sender, RoutedPropertyChangedEventArgs<double> e)
        {
            if (lagAudioPlayer != null)
            {
                lagAudioPlayer.Volume = e.NewValue;
            }
        }

        private string GetSelectedLagSfxTag()
        {
            if (SoundEffectCombo?.SelectedItem is ComboBoxItem item && item.Tag != null)
            {
                return item.Tag.ToString();
            }
            return "CHRONO";
        }

        private void SoundEffectCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
        {
            if (!IsLoaded) return;
            RegSet("LagSfxPreset", GetSelectedLagSfxTag());
        }

        private async void PreviewLagSfx_Click(object sender, RoutedEventArgs e)
        {
            bool prevEnabled = isLagSoundEnabled;
            isLagSoundEnabled = true;
            PlayDynamicLagSound(true);
            await Task.Delay(720);
            PlayDynamicLagSound(false);
            isLagSoundEnabled = prevEnabled;
        }

        private void PlayDynamicLagSound(bool isStart)
        {
            if (!isLagSoundEnabled) return;

            try
            {
                string preset = GetSelectedLagSfxTag();
                if (string.IsNullOrEmpty(lagSfxDir))
                {
                    lagSfxDir = Path.Combine(Path.GetTempPath(), "NullShiftSFX_v2");
                    Directory.CreateDirectory(lagSfxDir);
                }

                string soundPath = Path.Combine(lagSfxDir, $"{preset}_{(isStart ? "start" : "stop")}.wav");
                if (!File.Exists(soundPath))
                {
                    GenerateLagSfxWav(soundPath, preset, isStart);
                }

                if (File.Exists(soundPath))
                {
                    lagAudioPlayer.Stop();
                    lagAudioPlayer.Open(new Uri(soundPath));
                    lagAudioPlayer.Volume = VolumeSlider.Value;
                    lagAudioPlayer.Position = TimeSpan.Zero;
                    lagAudioPlayer.Play();
                }
            }
            catch (Exception ex)
            {
                AddLog($"[AUDIO ERROR] {ex.Message}");
            }
        }

        private void SetupLagCounter()
        {
            lagCounterTimer = new DispatcherTimer();
            lagCounterTimer.Interval = TimeSpan.FromSeconds(1);
            lagCounterTimer.Tick += (s, e) =>
            {
                if (lagOverlayText == null) return;
                lagCounterSeconds++;
                TimeSpan t = TimeSpan.FromSeconds(lagCounterSeconds);
                lagOverlayText.Text = $"TIMER: {t.Minutes:D2}:{t.Seconds:D2}";

                if (lagCounterSeconds >= 30) lagOverlayText.Foreground = Brushes.Red;
                else if (lagCounterSeconds >= 20) lagOverlayText.Foreground = Brushes.Yellow;
                else lagOverlayText.Foreground = (Brush)new BrushConverter().ConvertFrom("#00ff88");
            };
        }

        private void BtnCounterMode_Click(object sender, RoutedEventArgs e)
        {
            isLagCounterEnabled = !isLagCounterEnabled;
            if (isLagCounterEnabled)
            {
                IconCounterMode.SetResourceReference(TextBlock.ForegroundProperty, "AccentPrimary");
                TextCounterMode.SetResourceReference(TextBlock.ForegroundProperty, "AccentPrimary");
                TextCounterMode.Text = "TIMER: ON";
            }
            else
            {
                IconCounterMode.SetResourceReference(TextBlock.ForegroundProperty, "TextMuted");
                TextCounterMode.SetResourceReference(TextBlock.ForegroundProperty, "TextMuted");
                TextCounterMode.Text = "TIMER: OFF";
            }
        }

        private void StartLagCounter()
        {
            lagCounterSeconds = 0;
            if (lagOverlayWindow == null)
            {
                lagOverlayText = new TextBlock
                {
                    Text = "TIMER: 00:00",
                    FontSize = 26,
                    FontFamily = new FontFamily("Courier New"),
                    FontWeight = FontWeights.Bold,
                    Foreground = (Brush)new BrushConverter().ConvertFrom("#00ff88"),
                    Margin = new Thickness(10)
                };

                lagOverlayWindow = new Window
                {
                    WindowStyle = WindowStyle.None,
                    AllowsTransparency = true,
                    Background = Brushes.Transparent,
                    Topmost = true,
                    ShowInTaskbar = false,
                    Focusable = false,
                    SizeToContent = SizeToContent.WidthAndHeight,
                    Left = 10,
                    Top = 10
                };
                lagOverlayWindow.Content = lagOverlayText;
            }
            else
            {
                lagOverlayText.Text = "TIMER: 00:00";
                lagOverlayText.Foreground = (Brush)new BrushConverter().ConvertFrom("#00ff88");
            }
            lagOverlayWindow.Show();
            lagCounterTimer.Start();
        }

        private void StopLagCounter()
        {
            if (lagCounterTimer != null) lagCounterTimer.Stop();
            if (lagOverlayWindow != null) lagOverlayWindow.Hide();
            lagCounterSeconds = 0;
        }

        private void ToggleDirection_Shortcut()
        {
            if (LagToggleBtn.Content.ToString() == "STOP")
            {
                AddLog("[WARN] Cannot change direction while Lag Switch is active!");
                return;
            }

            if (currentDirection == "outbound")
            {
                currentDirection = "inbound";
                UpdateDirectionUI(BtnInbound);
            }
            else
            {
                currentDirection = "outbound";
                UpdateDirectionUI(BtnOutbound);
            }

            AddLog($"[HOTKEY] Direction switched to: {currentDirection.ToUpper()}");
        }

        private void UpdateDirectionUI(Button targetBtn)
        {
            BtnOutbound.SetResourceReference(Button.BackgroundProperty, "BgControl");
            BtnInbound.SetResourceReference(Button.BackgroundProperty, "BgControl");
            BtnBoth.SetResourceReference(Button.BackgroundProperty, "BgControl");
            BtnOutbound.SetResourceReference(Button.ForegroundProperty, "TextSecondary");
            BtnInbound.SetResourceReference(Button.ForegroundProperty, "TextSecondary");
            BtnBoth.SetResourceReference(Button.ForegroundProperty, "TextSecondary");

            targetBtn.SetResourceReference(Button.BackgroundProperty, "AccentPrimary");
            targetBtn.Foreground = (Brush)new BrushConverter().ConvertFrom("#09090B");

            if (!isLagSoundEnabled) return;

            try
            {
                string dir = targetBtn.Tag.ToString();
                if (dir == "inbound") inSoundPlayer?.Play();
                else if (dir == "outbound") outSoundPlayer?.Play();
            }
            catch { }
        }

        private void BtnPartialDropToggle_Click(object sender, RoutedEventArgs e)
        {
            isPartialDropEnabled = !isPartialDropEnabled;
            if (isPartialDropEnabled)
            {
                BtnPartialDropToggle.Content = "ON";
                BtnPartialDropToggle.Background = (Brush)new BrushConverter().ConvertFrom("#10B981");
                BtnPartialDropToggle.Foreground = (Brush)new BrushConverter().ConvertFrom("#09090B");
                AddLog("[LAG] Partial Drop (Desync): ENABLED");
            }
            else
            {
                BtnPartialDropToggle.Content = "OFF";
                BtnPartialDropToggle.Background = (Brush)new BrushConverter().ConvertFrom("#EF4444");
                BtnPartialDropToggle.Foreground = Brushes.White;
                AddLog("[LAG] Partial Drop: DISABLED");
            }
        }

        private async void ToggleLag_Click(object sender, RoutedEventArgs e)
        {
            if (LagToggleBtn.Content.ToString() == "START")
            {
                if (!int.TryParse(LagLatencyInput.Text.Trim(), out int lat) || lat < 0 ||
                    !int.TryParse(LagJitterInput.Text.Trim(), out int jit) || jit < 0)
                {
                    AddLog("[ERROR] Enter valid numeric latency and jitter values!");
                    return;
                }

                string ip = string.IsNullOrWhiteSpace(LagTargetIp.Text) ? "ALL" : LagTargetIp.Text.Trim();
                string port = string.IsNullOrWhiteSpace(LagTargetPort.Text) ? "ALL" : LagTargetPort.Text.Trim();
                string drop = isDropModeEnabled ? "True" : "False";
                string partialDrop = isPartialDropEnabled ? "True" : "False";

                int safeSizeVal = 100;
                if (!string.IsNullOrWhiteSpace(LagSafeSizeInput.Text) &&
                    (!int.TryParse(LagSafeSizeInput.Text.Trim(), out safeSizeVal) || safeSizeVal < 0))
                {
                    AddLog("[ERROR] Partial drop byte limit must be a valid number!");
                    return;
                }
                string safeSize = safeSizeVal.ToString();

                bool sent = await SendPipeCommandAsync($"LAG_START {lat} {jit} {ip} {port} {currentDirection} {drop} {partialDrop} {safeSize}");
                if (!sent) return;

                PlayDynamicLagSound(true);
                if (isLagCounterEnabled) StartLagCounter();

                LagToggleBtn.Content = "STOP";
                LagToggleBtn.Background = (Brush)new BrushConverter().ConvertFrom("#EF4444");
                LagToggleBtn.Foreground = Brushes.White;
                AddLog($"[LAG] Active. Mode: {currentDirection.ToUpper()} | Partial Drop: {partialDrop} ({safeSize}B)");
            }
            else
            {
                await SendPipeCommandAsync("LAG_STOP");

                PlayDynamicLagSound(false);
                StopLagCounter();

                LagToggleBtn.Content = "START";
                LagToggleBtn.Background = (Brush)new BrushConverter().ConvertFrom("#10B981");
                LagToggleBtn.Foreground = (Brush)new BrushConverter().ConvertFrom("#09090B");
                AddLog("[LAG] Stopped. Network traffic restored.");
            }
        }

        private void ToggleProcessFreeze_Click(object sender, RoutedEventArgs e)
        {
            isProcessFreezeEnabled = !isProcessFreezeEnabled;
            FreezeToggleBtn.Content = isProcessFreezeEnabled ? "ON" : "OFF";
            FreezeToggleBtn.Background = (Brush)new BrushConverter().ConvertFrom(isProcessFreezeEnabled ? "#10B981" : "#EF4444");
            FreezeToggleBtn.Foreground = isProcessFreezeEnabled ? (Brush)new BrushConverter().ConvertFrom("#09090B") : Brushes.White;
            AddLog(isProcessFreezeEnabled ? "[FREEZE] Process Freezer enabled. Hold hotkey to suspend." : "[FREEZE] Process Freezer disabled.");
        }

        private void ToggleTimeDilation_Click(object sender, RoutedEventArgs e)
        {
            isTimeDilationEnabled = !isTimeDilationEnabled;
            TimeDilationToggleBtn.Content = isTimeDilationEnabled ? "ON" : "OFF";
            TimeDilationToggleBtn.Background = (Brush)new BrushConverter().ConvertFrom(isTimeDilationEnabled ? "#10B981" : "#EF4444");
            TimeDilationToggleBtn.Foreground = isTimeDilationEnabled ? (Brush)new BrushConverter().ConvertFrom("#09090B") : Brushes.White;

            if (isTimeDilationEnabled)
            {
                if (int.TryParse(TimeDilationMsInput.Text, out int ms) && ms > 0)
                    timeDilationMs = ms;
                else
                    timeDilationMs = 50;

                AddLog($"[TIME] Time Dilation enabled ({timeDilationMs}ms). Hold hotkey.");
            }
            else
            {
                AddLog("[TIME] Time Dilation disabled.");
            }
        }

        private bool IsColorChanged(uint c1, uint c2, int threshold)
        {

            byte r1 = (byte)(c1 & 0xFF);
            byte g1 = (byte)((c1 >> 8) & 0xFF);
            byte b1 = (byte)((c1 >> 16) & 0xFF);

            byte r2 = (byte)(c2 & 0xFF);
            byte g2 = (byte)((c2 >> 8) & 0xFF);
            byte b2 = (byte)((c2 >> 16) & 0xFF);

            return (Math.Abs(r1 - r2) > threshold ||
                    Math.Abs(g1 - g2) > threshold ||
                    Math.Abs(b1 - b2) > threshold);
        }

        private void LoadLua_Click(object sender, RoutedEventArgs e)
        {
            OpenFileDialog openFileDialog = new OpenFileDialog();
            openFileDialog.Filter = "Lua Scripts (*.lua)|*.lua|Text Files (*.txt)|*.txt|All Files (*.*)|*.*";

            if (openFileDialog.ShowDialog() == true)
            {
                LuaCodeEditor.Text = File.ReadAllText(openFileDialog.FileName);
                AddLog($"[LUA] Loaded {Path.GetFileName(openFileDialog.FileName)}.");
            }
        }

        private void SaveLua_Click(object sender, RoutedEventArgs e)
        {
            SaveFileDialog saveFileDialog = new SaveFileDialog();
            saveFileDialog.Filter = "Lua Script (*.lua)|*.lua";
            saveFileDialog.FileName = "script.lua";

            if (saveFileDialog.ShowDialog() == true)
            {
                File.WriteAllText(saveFileDialog.FileName, LuaCodeEditor.Text);
                AddLog("[LUA] Script saved.");
            }
        }

        private async void RunLua_Click(object sender, RoutedEventArgs e)
        {
            try
            {
                string tempScriptPath = Path.Combine(Path.GetTempPath(), "nullshift_temp_script.lua");
                File.WriteAllText(tempScriptPath, LuaCodeEditor.Text);

                await SendCommandToCpp($"LUA_RUN:{tempScriptPath}");

                isLuaRunning = true;
                LuaRunBtn.IsEnabled = false;
                LuaStopBtn.IsEnabled = true;
                LuaStatusText.Text = "Status: Running";
                LuaStatusText.Foreground = (Brush)new BrushConverter().ConvertFrom("#10B981");
                AddLog("[LUA] Script started.");
            }
            catch (Exception ex)
            {
                AddLog($"[LUA ERROR] {ex.Message}");
            }
        }

        private async void StopLua_Click(object sender, RoutedEventArgs e)
        {
            await SendCommandToCpp("LUA_STOP");

            isLuaRunning = false;
            LuaRunBtn.IsEnabled = true;
            LuaStopBtn.IsEnabled = false;
            LuaStatusText.Text = "Status: Stopped";
            LuaStatusText.Foreground = (Brush)new BrushConverter().ConvertFrom("#EF4444");
            AddLog("[LUA] Script stopped.");
        }

        private void StartBinding_Click(object sender, RoutedEventArgs e)
        {
            if (currentBindingButton != null)
            {
                currentBindingButton.Content = previousBindingContent;
                currentBindingButton.Foreground = (Brush)new BrushConverter().ConvertFrom("#F59E0B");
            }

            currentBindingButton = sender as Button;
            previousBindingContent = currentBindingButton.Content?.ToString() ?? "[Unbound]";
            if (e != null) currentBindingAction = currentBindingButton.Tag?.ToString();

            currentBindingButton.Content = "[Press]";
            currentBindingButton.Foreground = (Brush)new BrushConverter().ConvertFrom("#10B981");
        }

        private void SaveCurrentBind(int vk)
        {
            if (currentBindingAction == "ESP") bindEsp = vk;
            else if (currentBindingAction == "GODMODE") bindGodMode = vk;
            else if (currentBindingAction == "ADD_COORD") bindAddCoord = vk;
            else if (currentBindingAction == "AUTOCLICK") bindAutoClick = vk;
            else if (currentBindingAction == "REMAPPER_TRIGGER") bindRemapperTrigger = vk;
            else if (currentBindingAction == "REMAPPER_TARGET") bindRemapperTarget = vk;
            else if (currentBindingAction == "HOLD_L") bindHoldL = vk;
            else if (currentBindingAction == "HOLD_R") bindHoldR = vk;
            else if (currentBindingAction == "TRIGGER") bindTrigger = vk;
            else if (currentBindingAction == "LAG_TOGGLE") bindLagToggle = vk;
            else if (currentBindingAction == "FREEZE_TOGGLE") bindProcessFreeze = vk;
            else if (currentBindingAction == "TIME_DILATION_TOGGLE") bindTimeDilation = vk;
            else if (currentBindingAction == "LUA_RUN") bindLuaRun = vk;
            else if (currentBindingAction == "LUA_STOP") bindLuaStop = vk;
            else if (currentBindingAction == "DIRECTION_TOGGLE") bindDirectionToggle = vk;
            else if (currentBindingAction == "VISUAL_FX") bindVisualFx = vk;
            else if (currentBindingAction == "GFX_WIREFRAME") bindGfxWireframe = vk;
            else if (currentBindingAction == "GFX_SEETHROUGH") bindGfxSeeThrough = vk;
            else if (currentBindingAction == "GFX_NODEPTHWRITE") bindGfxNoDepthWrite = vk;
            else if (currentBindingAction == "GFX_NOCULL") bindGfxNoCull = vk;
            else if (currentBindingAction == "GFX_DEPTHBIAS") bindGfxDepthBias = vk;
            else if (currentBindingAction == "GFX_HIDEGEO") bindGfxHideGeo = vk;
            else if (currentBindingAction.StartsWith("TP_"))
            {
                tpBinds[currentBindingAction.Substring(3)] = vk;
            }

            if (vk != 0) keyStates[vk] = true;

            currentBindingButton = null;
            currentBindingAction = "";
            previousBindingContent = "";
        }

        private void Window_PreviewKeyDown(object sender, KeyEventArgs e)
        {
            if (currentBindingButton != null)
            {
                e.Handled = true;
                Key actualKey = (e.Key == Key.System) ? e.SystemKey : e.Key;
                int vk = KeyInterop.VirtualKeyFromKey(actualKey);

                if (actualKey == Key.Escape)
                {
                    vk = 0;
                    currentBindingButton.Content = "[Unbound]";
                }
                else
                {
                    currentBindingButton.Content = "[" + actualKey.ToString() + "]";
                }

                currentBindingButton.Foreground = (Brush)new BrushConverter().ConvertFrom("#F59E0B");
                SaveCurrentBind(vk);
            }
        }

        private void Window_PreviewMouseDown(object sender, MouseButtonEventArgs e)
        {
            if (currentBindingButton != null)
            {
                int vk = 0;
                string keyName = "";

                if (e.ChangedButton == MouseButton.XButton1) { vk = 0x05; keyName = "Mouse 4"; }
                else if (e.ChangedButton == MouseButton.XButton2) { vk = 0x06; keyName = "Mouse 5"; }
                else if (e.ChangedButton == MouseButton.Middle) { vk = 0x04; keyName = "Mouse 3"; }
                else if (e.ChangedButton == MouseButton.Left || e.ChangedButton == MouseButton.Right)
                {
                    vk = 0;
                    currentBindingButton.Content = "[Unbound]";
                    currentBindingButton.Foreground = (Brush)new BrushConverter().ConvertFrom("#F59E0B");
                    SaveCurrentBind(vk);
                    return;
                }

                if (vk != 0)
                {
                    e.Handled = true;
                    currentBindingButton.Content = $"[{keyName}]";
                    currentBindingButton.Foreground = (Brush)new BrushConverter().ConvertFrom("#F59E0B");
                    SaveCurrentBind(vk);
                }
            }
        }

        private void KeyTimer_Tick(object sender, EventArgs e)
        {
            if (currentBindingButton != null) return;

            CheckAndExecuteBind(bindGodMode, () => ToggleGodMode_Click(null, null));
            CheckAndExecuteBind(bindAddCoord, () => SaveCoord_Click(null, null));
            CheckAndExecuteBind(bindAutoClick, () => ToggleAutoClick_Click(null, null));
            CheckAndExecuteBind(bindHoldL, () => ToggleHoldL_Click(null, null));
            CheckAndExecuteBind(bindHoldR, () => ToggleHoldR_Click(null, null));
            CheckAndExecuteBind(bindLuaRun, () => { if (!isLuaRunning) RunLua_Click(null, null); });
            CheckAndExecuteBind(bindLuaStop, () => { if (isLuaRunning) StopLua_Click(null, null); });
            CheckAndExecuteBind(bindLagToggle, () => ToggleLag_Click(null, null));
            CheckAndExecuteBind(bindDirectionToggle, () => ToggleDirection_Shortcut());
            CheckAndExecuteBind(bindVisualFx, () => ToggleVisualFx_Click(null, null));
            CheckAndExecuteBind(bindGfxWireframe, () => ToggleGfxWireframe_Click(null, null));
            CheckAndExecuteBind(bindGfxSeeThrough, () => ToggleGfxSeeThrough_Click(null, null));
            CheckAndExecuteBind(bindGfxNoDepthWrite, () => ToggleGfxNoDepthWrite_Click(null, null));
            CheckAndExecuteBind(bindGfxNoCull, () => ToggleGfxNoCull_Click(null, null));
            CheckAndExecuteBind(bindGfxDepthBias, () => ToggleGfxDepthBias_Click(null, null));
            CheckAndExecuteBind(bindGfxHideGeo, () => ToggleGfxHideGeo_Click(null, null));

            if (isRemapperEnabled && bindRemapperTrigger != 0 && bindRemapperTarget != 0)
            {

                bool isTriggerDown = (GetAsyncKeyState(bindRemapperTrigger) & 0x8000) != 0;

                if (isTriggerDown && !wasRemapperTriggerDown)
                {

                    keybd_event((byte)bindRemapperTarget, 0, 0, 0);
                    wasRemapperTriggerDown = true;
                }
                else if (!isTriggerDown && wasRemapperTriggerDown)
                {

                    keybd_event((byte)bindRemapperTarget, 0, KEYEVENTF_KEYUP, 0);
                    wasRemapperTriggerDown = false;
                }
            }

            foreach (var b in tpBinds.ToList())
            {
                string coordName = b.Key;
                CheckAndExecuteBind(b.Value, () => {
                    if (tpCoords.TryGetValue(coordName, out var coords))
                    {
                        _ = SendCommandToCpp($"TELEPORT:{coordName}:{coords.addrX}:{coords.addrY}:{coords.addrZ}");
                    }
                });
            }
        }

        private void CheckAndExecuteBind(int vk, Action action)
        {
            if (vk == 0) return;
            bool isDown = (GetAsyncKeyState(vk) & 0x8000) != 0;

            if (!keyStates.ContainsKey(vk)) keyStates[vk] = false;

            if (isDown && !keyStates[vk])
            {
                keyStates[vk] = true;

                action();
            }
            else if (!isDown)
            {
                keyStates[vk] = false;
            }
        }

        private void SaveConfig_Click(object sender, RoutedEventArgs e)
        {
            string confName = "Config " + (ConfigListPanel.Children.Count + 1);
            string data = $"{confName}|0|0|0|0|0|0|{bindGodMode}|{bindAddCoord}|{bindAutoClick}|{bindHoldL}|{bindHoldR}|{AddrPosX.Text}|{AddrPosY.Text}|{AddrPosZ.Text}|0x0|0x0|{bindLuaRun}|{bindLuaStop}";

            string existing = RegGet("Configs", "");
            string updated = string.IsNullOrWhiteSpace(existing) ? data : (existing + "\n" + data);
            RegSet("Configs", updated);

            LoadConfigsList();
            AddLog($"{confName} saved (embedded registry).");
        }

        private void LoadConfigsList()
        {
            ConfigListPanel.Children.Clear();
            string raw = RegGet("Configs", "");
            if (string.IsNullOrWhiteSpace(raw)) return;

            string[] lines = raw.Split(new[] { '\r', '\n' }, StringSplitOptions.RemoveEmptyEntries);
            foreach (var line in lines)
            {
                if (string.IsNullOrWhiteSpace(line)) continue;

                string[] p = line.Split('|');
                if (p.Length < 12) continue;

                Grid row = new Grid { Margin = new Thickness(0, 0, 0, 5) };
                row.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
                row.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(60) });
                row.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(30) });

                TextBlock nameBlock = new TextBlock
                {
                    Text = $"📄 {p[0]}",
                    Foreground = (Brush)new BrushConverter().ConvertFrom("#F59E0B"),
                    FontFamily = new FontFamily("Consolas"),
                    VerticalAlignment = VerticalAlignment.Center
                };
                Grid.SetColumn(nameBlock, 0);

                Button loadBtn = new Button
                {
                    Content = "LOAD",
                    Background = (Brush)new BrushConverter().ConvertFrom("#10B981"),
                    Foreground = (Brush)new BrushConverter().ConvertFrom("#09090B"),
                    BorderThickness = new Thickness(0),
                    Cursor = Cursors.Hand,
                    FontWeight = FontWeights.Bold
                };

                loadBtn.Click += (s, e) => {
                    int.TryParse(p[7], out bindGodMode);
                    int.TryParse(p[8], out bindAddCoord);
                    int.TryParse(p[9], out bindAutoClick);
                    int.TryParse(p[10], out bindHoldL);
                    int.TryParse(p[11], out bindHoldR);

                    if (p.Length >= 17)
                    {
                        AddrPosX.Text = p[12];
                        AddrPosY.Text = p[13];
                        AddrPosZ.Text = p[14];
                    }
                    if (p.Length >= 19)
                    {
                        int.TryParse(p[17], out bindLuaRun);
                        int.TryParse(p[18], out bindLuaStop);
                    }

                    if (BtnBindLuaRun != null) BtnBindLuaRun.Content = bindLuaRun == 0 ? "[Key]" : "[Bound]";
                    if (BtnBindLuaStop != null) BtnBindLuaStop.Content = bindLuaStop == 0 ? "[Key]" : "[Bound]";

                    BtnBindGodMode.Content = bindGodMode == 0 ? "[Unbound]" : "[Key]";
                    BtnBindAddCoord.Content = bindAddCoord == 0 ? "[Unbound]" : "[Key]";
                    BtnBindAutoClick.Content = bindAutoClick == 0 ? "[Unbound]" : "[Key]";
                    BtnBindHoldL.Content = bindHoldL == 0 ? "[Unbound]" : "[Key]";
                    BtnBindHoldR.Content = bindHoldR == 0 ? "[Unbound]" : "[Key]";

                    AddLog($"{p[0]} loaded.");
                };
                Grid.SetColumn(loadBtn, 1);

                Button delBtn = new Button
                {
                    Content = "✕",
                    Background = Brushes.Transparent,
                    Foreground = (Brush)new BrushConverter().ConvertFrom("#EF4444"),
                    BorderThickness = new Thickness(0),
                    Cursor = Cursors.Hand
                };

                delBtn.Click += (s, e) => {
                    var currentLines = RegGet("Configs", "").Split(new[] { '\r', '\n' }, StringSplitOptions.RemoveEmptyEntries);
                    var remaining = currentLines.Where(l => l != line);
                    RegSet("Configs", string.Join("\n", remaining));
                    LoadConfigsList();
                };
                Grid.SetColumn(delBtn, 2);

                row.Children.Add(nameBlock);
                row.Children.Add(loadBtn);
                row.Children.Add(delBtn);
                ConfigListPanel.Children.Add(row);
            }
        }

        private void AddLog(string msg)
        {
            LogConsole.AppendText($"> {msg}\n");
            LogConsole.ScrollToEnd();
            StatusText.Text = msg;
        }

        private async void StartLogServer()
        {
            var token = appCts.Token;
            while (!token.IsCancellationRequested)
            {
                try
                {
                    using (var server = new NamedPipeServerStream("LogPipe", PipeDirection.In, 1, PipeTransmissionMode.Byte, PipeOptions.Asynchronous))
                    {
                        await server.WaitForConnectionAsync(token);
                        using (var reader = new StreamReader(server))
                        {
                            string msg = await reader.ReadToEndAsync();
                            if (!string.IsNullOrWhiteSpace(msg) && !isClosing)
                            {
                                if (msg.StartsWith("__SCAN__:"))
                                {
                                    string payload = msg.Substring(9);
                                    _ = Dispatcher.BeginInvoke(new Action(() => HandleScanResults(payload)));
                                }
                                else if (msg.StartsWith("__PEEK__:"))
                                {
                                    string payload = msg.Substring(9);
                                    _ = Dispatcher.BeginInvoke(new Action(() => HandleXyzPeek(payload)));
                                }
                                else if (msg.StartsWith("__LIVE__:"))
                                {
                                    string payload = msg.Substring(9);
                                    _ = Dispatcher.BeginInvoke(new Action(() => HandleLiveValues(payload)));
                                }
                                else if (msg.StartsWith("__MEMLIVE__:"))
                                {
                                    string payload = msg.Substring(12);
                                    _ = Dispatcher.BeginInvoke(new Action(() => HandleMemoryLiveValues(payload)));
                                }
                                else
                                {
                                    _ = Dispatcher.BeginInvoke(new Action(() => AddLog(msg)));
                                }
                            }
                        }
                    }
                }
                catch (OperationCanceledException)
                {
                    break;
                }
                catch
                {
                    try { await Task.Delay(100, token); } catch { break; }
                }
            }
        }

        private async Task<bool> SendCommandToCppWithResult(string command, int retries = 3, bool silent = false)
        {
            for (int i = 0; i < retries; i++)
            {
                try
                {
                    using (var client = new NamedPipeClientStream(".", "EspPipe", PipeDirection.Out))
                    {
                        await client.ConnectAsync(500);
                        using (var writer = new StreamWriter(client) { AutoFlush = true })
                        {
                            await writer.WriteAsync(command);
                        }
                    }
                    return true;
                }
                catch
                {
                    if (i < retries - 1)
                    {
                        await Task.Delay(100);
                    }
                }
            }
            if (!isClosing && !silent)
            {
                AddLog($"[WARN] Command failed after {retries} retries: {command}");
            }
            return false;
        }

        private async Task SendCommandToCpp(string command)
        {
            await SendCommandToCppWithResult(command);
        }

        private async Task<bool> SendPipeCommandAsync(string command)
        {
            await pyPipeLock.WaitAsync();
            try
            {
                return await Task.Run(() =>
                {
                    try
                    {
                        using (var pipeServer = new NamedPipeServerStream(
                            "NullShiftPipe",
                            PipeDirection.Out,
                            1,
                            PipeTransmissionMode.Byte,
                            PipeOptions.Asynchronous))
                        {
                            var asyncResult = pipeServer.BeginWaitForConnection(null, null);

                            if (asyncResult.AsyncWaitHandle.WaitOne(2500))
                            {
                                pipeServer.EndWaitForConnection(asyncResult);
                                using (var writer = new StreamWriter(pipeServer) { AutoFlush = true })
                                {
                                    writer.WriteLine(command);
                                }
                                return true;
                            }
                            else
                            {
                                LogFromBackground("[ERROR] Lag engine unreachable! Timeout.");
                                return false;
                            }
                        }
                    }
                    catch (Exception ex)
                    {
                        LogFromBackground("[ERROR] Pipe connection error: " + ex.Message);
                        return false;
                    }
                });
            }
            finally
            {
                pyPipeLock.Release();
            }
        }

        private string GetSelectedScanType()
        {
            if (ScanTypeCombo?.SelectedItem is ComboBoxItem item && item.Tag != null)
                return item.Tag.ToString();
            return "BYTE4";
        }

        private string GetSelectedScanMode()
        {
            if (ScanModeCombo?.SelectedItem is ComboBoxItem item && item.Tag != null)
                return item.Tag.ToString();
            return "EXACT";
        }

        private void SwitchScannerLeftView_Click(object sender, RoutedEventArgs e)
        {
            if (!(sender is Button btn)) return;
            bool showResults = btn.Tag?.ToString() == "RESULTS";

            ScanResultsPanel.Visibility = showResults ? Visibility.Visible : Visibility.Collapsed;
            ScanCtPanel.Visibility = showResults ? Visibility.Collapsed : Visibility.Visible;

            if (showResults)
            {
                BtnScanViewResults.SetResourceReference(Button.BackgroundProperty, "BgTabActive");
                BtnScanViewResults.SetResourceReference(Button.ForegroundProperty, "TextPrimary");
                BtnScanViewCt.Background = Brushes.Transparent;
                BtnScanViewCt.SetResourceReference(Button.ForegroundProperty, "TextSecondary");
            }
            else
            {
                BtnScanViewCt.SetResourceReference(Button.BackgroundProperty, "BgTabActive");
                BtnScanViewCt.SetResourceReference(Button.ForegroundProperty, "TextPrimary");
                BtnScanViewResults.Background = Brushes.Transparent;
                BtnScanViewResults.SetResourceReference(Button.ForegroundProperty, "TextSecondary");
            }
        }

        private static string ThreeStateToPref(bool? state)
        {
            if (state == true) return "2";
            if (state == false) return "1";
            return "0";
        }

        private void ScanModeCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
        {
            if (!IsLoaded || ScanValue2Input == null || ColScanVal2 == null) return;
            string mode = GetSelectedScanMode();
            bool isBetween = mode == "BETWEEN";
            ScanValue2Input.Visibility = isBetween ? Visibility.Visible : Visibility.Collapsed;
            ColScanVal2.Width = isBetween ? new GridLength(1, GridUnitType.Star) : new GridLength(0);
        }

        private void ScanTypeCombo_SelectionChanged(object sender, SelectionChangedEventArgs e)
        {
            if (!IsLoaded || ScanFloatOptsGrid == null || ScanStringOptsPanel == null) return;
            string t = GetSelectedScanType();
            bool isFloat = (t == "FLOAT" || t == "DOUBLE" || t == "ALL");
            bool isStr = (t == "STRING");
            ScanFloatOptsGrid.Visibility = isFloat ? Visibility.Visible : Visibility.Collapsed;
            ScanStringOptsPanel.Visibility = isStr ? Visibility.Visible : Visibility.Collapsed;

            if (ScanAlignInput != null && RadFastAlign.IsChecked == true)
            {
                if (t == "BYTE1" || t == "STRING" || t == "AOB") ScanAlignInput.Text = "1";
                else if (t == "BYTE2") ScanAlignInput.Text = "2";
                else ScanAlignInput.Text = "4";
            }
        }

        private async void BtnFirstScan_Click(object sender, RoutedEventArgs e)
        {
            if (!isScanActive)
            {
                string type = GetSelectedScanType();
                string mode = GetSelectedScanMode();
                string val1 = ScanValueInput.Text.Trim();
                string val2 = ScanValue2Input.Text.Trim();

                if (mode != "UNKNOWN" && string.IsNullOrEmpty(val1))
                {
                    AddLog("[SCANNER] Enter a value to scan or select 'Unknown initial value'.");
                    return;
                }
                if (mode == "BETWEEN" && string.IsNullOrEmpty(val2))
                {
                    AddLog("[SCANNER] Enter both min and max values for 'Value between'.");
                    return;
                }
                if (mode == "INCREASED" || mode == "INCREASED_BY" || mode == "DECREASED" || mode == "DECREASED_BY" || mode == "CHANGED" || mode == "UNCHANGED")
                {
                    mode = "EXACT";
                }

                string hexFlag = ChkScanHex.IsChecked == true ? "1" : "0";
                string notFlag = ChkScanNot.IsChecked == true ? "1" : "0";
                string roundStr = (ScanRoundingCombo?.SelectedItem is ComboBoxItem ri && ri.Tag != null) ? ri.Tag.ToString() : "0";
                string caseFlag = ChkScanCase.IsChecked == true ? "1" : "0";
                string utf16Flag = ChkScanUtf16.IsChecked == true ? "1" : "0";
                string startHex = string.IsNullOrWhiteSpace(ScanStartInput.Text) ? "0" : ScanStartInput.Text.Trim();
                string stopHex = string.IsNullOrWhiteSpace(ScanStopInput.Text) ? "00007fffffffffff" : ScanStopInput.Text.Trim();
                string wPref = ThreeStateToPref(ChkScanWritable.IsChecked);
                string xPref = ThreeStateToPref(ChkScanExecutable.IsChecked);
                string cPref = ThreeStateToPref(ChkScanCopyOnWrite.IsChecked);
                string privFlag = ChkMemPrivate.IsChecked == true ? "1" : "0";
                string imgFlag = ChkMemImage.IsChecked == true ? "1" : "0";
                string mapFlag = ChkMemMapped.IsChecked == true ? "1" : "0";
                string fastFlag = ChkScanFast.IsChecked == true ? "1" : "0";
                string fastMethod = RadFastLastDigits.IsChecked == true ? "1" : "0";
                string alignStr = string.IsNullOrWhiteSpace(ScanAlignInput.Text) ? "4" : ScanAlignInput.Text.Trim();
                string pauseFlag = ChkScanPause.IsChecked == true ? "1" : "0";

                ScanResultCountText.Text = "Scanning...";
                await SendCommandToCpp($"SCAN_FIRST|{type}|{mode}|{hexFlag}|{notFlag}|{roundStr}|{caseFlag}|{utf16Flag}|{startHex}|{stopHex}|{wPref}|{xPref}|{cPref}|{privFlag}|{imgFlag}|{mapFlag}|{fastFlag}|{fastMethod}|{alignStr}|{pauseFlag}|{val1}|{val2}");

                isScanActive = true;
                BtnFirstScan.Content = "New Scan";
                BtnFirstScan.Background = (Brush)new BrushConverter().ConvertFrom("#F59E0B");
                BtnFirstScan.Foreground = (Brush)new BrushConverter().ConvertFrom("#09090B");
                BtnNextScan.IsEnabled = true;
                ScanTypeCombo.IsEnabled = false;
            }
            else
            {
                await SendCommandToCpp("SCAN_RESET");
                isScanActive = false;
                BtnFirstScan.Content = "First Scan";
                BtnFirstScan.SetResourceReference(Button.BackgroundProperty, "AccentPrimary");
                BtnFirstScan.Foreground = (Brush)new BrushConverter().ConvertFrom("#09090B");
                BtnNextScan.IsEnabled = false;
                BtnUndoScan.IsEnabled = false;
                ScanTypeCombo.IsEnabled = true;
                ScanResultsList.Items.Clear();
                ScanResultCountText.Text = "Found: 0";
                XyzPeekText.Text = "XYZ Peek: Select a result to inspect +0 / +4 / +8";
            }
        }

        private async void BtnNextScan_Click(object sender, RoutedEventArgs e)
        {
            if (!isScanActive) return;
            string mode = GetSelectedScanMode();
            if (mode == "UNKNOWN") mode = "CHANGED";
            string val1 = ScanValueInput.Text.Trim();
            string val2 = ScanValue2Input.Text.Trim();

            bool needVal1 = (mode == "EXACT" || mode == "BIGGER" || mode == "SMALLER" || mode == "BETWEEN" || mode == "INCREASED_BY" || mode == "DECREASED_BY");
            if (needVal1 && string.IsNullOrEmpty(val1))
            {
                AddLog("[SCANNER] Enter a value for this scan type.");
                return;
            }

            string hexFlag = ChkScanHex.IsChecked == true ? "1" : "0";
            string notFlag = ChkScanNot.IsChecked == true ? "1" : "0";
            string roundStr = (ScanRoundingCombo?.SelectedItem is ComboBoxItem ri && ri.Tag != null) ? ri.Tag.ToString() : "0";
            string pauseFlag = ChkScanPause.IsChecked == true ? "1" : "0";

            ScanResultCountText.Text = "Filtering...";
            await SendCommandToCpp($"SCAN_NEXT|{mode}|{hexFlag}|{notFlag}|{roundStr}|{pauseFlag}|{val1}|{val2}");
        }

        private async void BtnUndoScan_Click(object sender, RoutedEventArgs e)
        {
            await SendCommandToCpp("SCAN_UNDO");
        }

        private async void ScanRefresh_Click(object sender, RoutedEventArgs e) => await SendCommandToCpp("SCAN_REFRESH");

        private void HandleScanResults(string payload)
        {
            var topParts = payload.Split(new[] { '|' }, 4);
            if (topParts.Length < 4) return;

            string countStr = topParts[0];
            bool hasUndo = topParts[1] == "1";
            bool isSnapshot = topParts[2] == "1";
            string listPart = topParts[3];

            ScanResultCountText.Text = isSnapshot ? "Snapshot Ready" : $"Found: {countStr}";
            BtnUndoScan.IsEnabled = hasUndo;
            ScanResultsList.Items.Clear();

            if (!string.IsNullOrWhiteSpace(listPart))
            {
                var greenBrush = (Brush)new BrushConverter().ConvertFrom("#10B981");
                var normalBrush = (Brush)new BrushConverter().ConvertFrom("#CBD5E1");
                var items = listPart.Split(new[] { ';' }, StringSplitOptions.RemoveEmptyEntries);
                foreach (var item in items)
                {
                    var cols = item.Split('=');
                    if (cols.Length >= 5)
                    {
                        string hexAddr = cols[0];
                        string staticLabel = cols[1];
                        string typeShort = cols[2];
                        string curVal = cols[3];
                        string prevVal = cols[4];

                        bool isStatic = !string.IsNullOrEmpty(staticLabel);
                        string displayAddr = isStatic ? staticLabel : hexAddr;
                        if (displayAddr.Length > 18) displayAddr = hexAddr;

                        var lbi = new ListBoxItem
                        {
                            Content = $"{displayAddr,-18} {curVal,-9} {prevVal}",
                            Foreground = isStatic ? greenBrush : normalBrush,
                            ToolTip = isStatic ? $"{staticLabel} ({hexAddr}) [{typeShort}]" : $"{hexAddr} [{typeShort}]",
                            Tag = new string[] { hexAddr, staticLabel, typeShort, curVal }
                        };
                        ScanResultsList.Items.Add(lbi);
                    }
                }
            }
        }

        private string GetSelectedScanAddress()
        {
            if (ScanResultsList.SelectedItem is ListBoxItem lbi && lbi.Tag is string[] meta && meta.Length >= 1)
                return meta[0];
            return null;
        }

        private async void ScanResultsList_SelectionChanged(object sender, SelectionChangedEventArgs e)
        {
            string addr = GetSelectedScanAddress();
            if (!string.IsNullOrEmpty(addr))
            {
                await SendCommandToCpp($"SCAN_PEEK_XYZ:{addr}");
            }
        }

        private void HandleXyzPeek(string payload)
        {
            var parts = payload.Split(new[] { ';' }, StringSplitOptions.RemoveEmptyEntries);
            if (parts.Length == 4)
            {
                XyzPeekText.Text = $"[-4] {parts[0]}  |  [+0] {parts[1]}\n[+4] {parts[2]}  |  [+8] {parts[3]}";
            }
        }

        private void AssignScanToXyz_Click(object sender, RoutedEventArgs e)
        {
            string addrStr = GetSelectedScanAddress();
            if (string.IsNullOrEmpty(addrStr))
            {
                AddLog("[SCANNER] Select an address from the list first!");
                return;
            }

            string clean = addrStr.StartsWith("0x", StringComparison.OrdinalIgnoreCase) ? addrStr.Substring(2) : addrStr;
            if (!ulong.TryParse(clean, NumberStyles.HexNumber, CultureInfo.InvariantCulture, out ulong baseAddr))
            {
                AddLog("[SCANNER] Invalid hex address!");
                return;
            }

            AddrPosX.Text = $"0x{baseAddr:X}";
            AddrPosY.Text = $"0x{(baseAddr + 4):X}";
            AddrPosZ.Text = $"0x{(baseAddr + 8):X}";
            OffsetsX.Text = OffsetsY.Text = OffsetsZ.Text = "";
            AddLog($"[SCANNER] XYZ assigned: X=0x{baseAddr:X}, Y=0x{(baseAddr + 4):X}, Z=0x{(baseAddr + 8):X}");
        }

        private void AssignScanToMemoryCard_Click(object sender, RoutedEventArgs e)
        {
            if (!(ScanResultsList.SelectedItem is ListBoxItem lbi) || !(lbi.Tag is string[] meta) || meta.Length < 4)
            {
                AddLog("[SCANNER] Select an address from the list first!");
                return;
            }

            string addrStr = meta[0];
            string staticLabel = meta[1];
            string typeShort = meta[2];
            string curVal = meta[3];

            string cardType = typeShort == "FLT" ? "FLOAT" : (typeShort == "DBL" ? "DOUBLE" : "INT");
            string cardName = !string.IsNullOrEmpty(staticLabel) ? staticLabel : $"Scan {memoryCards.Count + 1}";

            AddMemoryCard(cardName, addrStr, cardType, curVal);
            AddLog($"[SCANNER] Added '{addrStr}' ({cardType}) to Memory Cards.");
        }

        private void ImportCtFile_Click(object sender, RoutedEventArgs e)
        {
            OpenFileDialog dlg = new OpenFileDialog
            {
                Filter = "Cheat Engine Table (*.ct)|*.ct|All Files (*.*)|*.*"
            };

            if (dlg.ShowDialog() != true) return;

            try
            {
                XDocument doc = XDocument.Load(dlg.FileName);
                importedCtEntries.Clear();
                CtEntriesList.Items.Clear();

                foreach (var entry in doc.Descendants("CheatEntry"))
                {
                    string addrRaw = entry.Element("Address")?.Value?.Trim();
                    if (string.IsNullOrEmpty(addrRaw)) continue;

                    string desc = (entry.Element("Description")?.Value ?? "Unnamed").Trim().Trim('"');
                    string modName = "";
                    string baseAddr = addrRaw;

                    int plusIdx = addrRaw.IndexOf('+');
                    if (plusIdx > 0)
                    {
                        modName = addrRaw.Substring(0, plusIdx).Trim().Trim('"');
                        baseAddr = addrRaw.Substring(plusIdx + 1).Trim();
                    }

                    if (!baseAddr.StartsWith("0x", StringComparison.OrdinalIgnoreCase))
                    {
                        baseAddr = "0x" + baseAddr;
                    }

                    var offsetsElem = entry.Element("Offsets");
                    string offsetsJoined = "";
                    if (offsetsElem != null)
                    {
                        var offList = offsetsElem.Elements("Offset")
                                                 .Select(x => x.Value.Trim())
                                                 .Where(x => !string.IsNullOrEmpty(x))
                                                 .Reverse()
                                                 .ToList();
                        offsetsJoined = string.Join(",", offList);
                    }

                    var ct = new CtEntry
                    {
                        Description = desc,
                        ModuleName = modName,
                        BaseAddress = baseAddr,
                        Offsets = offsetsJoined
                    };
                    importedCtEntries.Add(ct);
                    CtEntriesList.Items.Add(ct);
                }

                AddLog($"[.CT] Imported {importedCtEntries.Count} address/pointer entries.");
            }
            catch (Exception ex)
            {
                AddLog($"[.CT ERROR] Failed to parse file: {ex.Message}");
            }
        }

        private void AssignCtEntry_Click(object sender, RoutedEventArgs e)
        {
            int idx = CtEntriesList.SelectedIndex;
            if (idx < 0 || idx >= importedCtEntries.Count)
            {
                AddLog("[.CT] Select an entry from the list first!");
                return;
            }

            CtEntry entry = importedCtEntries[idx];
            Button btn = sender as Button;
            string target = btn?.Tag?.ToString() ?? "";

            if (!string.IsNullOrEmpty(entry.ModuleName) && string.IsNullOrWhiteSpace(DllNameInput.Text))
            {
                DllNameInput.Text = entry.ModuleName;
                AddLog($"[.CT] Module set to: {entry.ModuleName} (re-attach in System tab)");
            }

            if (target == "X")
            {
                AddrPosX.Text = entry.BaseAddress;
                OffsetsX.Text = entry.Offsets;
                AddLog($"[.CT] Pos X assigned: {entry.Description}");
            }
            else if (target == "Y")
            {
                AddrPosY.Text = entry.BaseAddress;
                OffsetsY.Text = entry.Offsets;
                AddLog($"[.CT] Pos Y assigned: {entry.Description}");
            }
            else if (target == "Z")
            {
                AddrPosZ.Text = entry.BaseAddress;
                OffsetsZ.Text = entry.Offsets;
                AddLog($"[.CT] Pos Z assigned: {entry.Description}");
            }
            else if (target == "MEM")
            {
                string fullPtr = BuildPointerString(entry.BaseAddress, entry.Offsets);
                AddMemoryCard(entry.Description, fullPtr, "INT", "100");
                AddLog($"[.CT] Added '{entry.Description}' to Memory Cards.");
            }
        }

        private async void LiveValueTimer_Tick(object sender, EventArgs e)
        {
            if (isClosing) return;
            if (isDx9ProxyActive || isVulkanLayerEnabled)
            {
                PollLiveGfxTelemetry();
            }
            if (isReadingLive) return;
            bool coordVisible = CoordTab.Visibility == Visibility.Visible;
            bool memVisible = MemoryTab.Visibility == Visibility.Visible;
            if (!coordVisible && !memVisible) return;

            isReadingLive = true;
            try
            {
                if (coordVisible)
                {
                    string px = BuildPointerString(AddrPosX.Text, OffsetsX.Text);
                    string py = BuildPointerString(AddrPosY.Text, OffsetsY.Text);
                    string pz = BuildPointerString(AddrPosZ.Text, OffsetsZ.Text);
                    await SendCommandToCppWithResult($"READ_LIVE:{px};{py};{pz};0x0;0x0", 1, true);
                }

                if (memVisible && memoryCards.Count > 0)
                {
                    var batchParts = memoryCards.Select(c => $"{c.Id},{c.GetTypeCode()},{c.AddrBox.Text.Trim()}");
                    string batchPayload = string.Join(";", batchParts);
                    await SendCommandToCppWithResult($"MEM_READ_BATCH:{batchPayload}", 1, true);
                }
            }
            catch { }
            finally
            {
                isReadingLive = false;
            }
        }

        private void HandleLiveValues(string payload)
        {
            var vals = payload.Split(';');
            if (vals.Length >= 3)
            {
                LivePosXText.Text = $"Live: {vals[0]}";
                LivePosYText.Text = $"Live: {vals[1]}";
                LivePosZText.Text = $"Live: {vals[2]}";
            }
        }

        private void HandleMemoryLiveValues(string payload)
        {
            var items = payload.Split(new[] { ';' }, StringSplitOptions.RemoveEmptyEntries);
            foreach (var entry in items)
            {
                int eq = entry.IndexOf('=');
                if (eq <= 0) continue;
                string id = entry.Substring(0, eq);
                string val = entry.Substring(eq + 1);
                var card = memoryCards.FirstOrDefault(c => c.Id == id);
                if (card != null)
                {
                    card.LiveText.Text = $"Live: {val}";
                }
            }
        }

        private void SaveGameProfile_Click(object sender, RoutedEventArgs e)
        {
            if (ProcessComboBox.SelectedItem == null)
            {
                AddLog("[PROFILE] Select a process first!");
                return;
            }

            string exeName = ProcessComboBox.SelectedItem.ToString();
            try
            {
                string existingXml = RegGet("GameProfilesXml", "");
                XDocument doc = !string.IsNullOrWhiteSpace(existingXml)
                    ? XDocument.Parse(existingXml)
                    : new XDocument(new XElement("GameProfiles"));

                XElement root = doc.Root;
                var existing = root.Elements("Profile")
                                   .FirstOrDefault(x => string.Equals((string)x.Attribute("Exe"), exeName, StringComparison.OrdinalIgnoreCase));
                existing?.Remove();

                var memCardsElem = new XElement("MemoryCards");
                foreach (var c in memoryCards)
                {
                    memCardsElem.Add(new XElement("Card",
                        new XAttribute("Name", c.NameBox.Text.Trim()),
                        new XAttribute("Address", c.AddrBox.Text.Trim()),
                        new XAttribute("Type", c.GetTypeCode()),
                        new XAttribute("Value", c.ValueBox.Text.Trim())
                    ));
                }

                root.Add(new XElement("Profile",
                    new XAttribute("Exe", exeName),
                    new XElement("DllName", DllNameInput.Text.Trim()),
                    new XElement("AddrPosX", AddrPosX.Text.Trim()),
                    new XElement("OffsetsX", OffsetsX.Text.Trim()),
                    new XElement("AddrPosY", AddrPosY.Text.Trim()),
                    new XElement("OffsetsY", OffsetsY.Text.Trim()),
                    new XElement("AddrPosZ", AddrPosZ.Text.Trim()),
                    new XElement("OffsetsZ", OffsetsZ.Text.Trim()),
                    memCardsElem
                ));

                RegSet("GameProfilesXml", doc.ToString(SaveOptions.DisableFormatting));
                AddLog($"[PROFILE] Saved profile for '{exeName}' ({memoryCards.Count} memory cards, zero-file storage).");
            }
            catch (Exception ex)
            {
                AddLog($"[PROFILE ERROR] Failed to save: {ex.Message}");
            }
        }

        private void TryLoadGameProfile(string exeName)
        {
            if (string.IsNullOrEmpty(exeName)) return;
            string existingXml = RegGet("GameProfilesXml", "");
            if (string.IsNullOrWhiteSpace(existingXml)) return;

            try
            {
                XDocument doc = XDocument.Parse(existingXml);
                var prof = doc.Root?.Elements("Profile")
                              .FirstOrDefault(x => string.Equals((string)x.Attribute("Exe"), exeName, StringComparison.OrdinalIgnoreCase));
                if (prof == null) return;

                DllNameInput.Text = prof.Element("DllName")?.Value ?? "";
                AddrPosX.Text = prof.Element("AddrPosX")?.Value ?? "0x0";
                OffsetsX.Text = prof.Element("OffsetsX")?.Value ?? "";
                AddrPosY.Text = prof.Element("AddrPosY")?.Value ?? "0x0";
                OffsetsY.Text = prof.Element("OffsetsY")?.Value ?? "";
                AddrPosZ.Text = prof.Element("AddrPosZ")?.Value ?? "0x0";
                OffsetsZ.Text = prof.Element("OffsetsZ")?.Value ?? "";

                var cardsElem = prof.Element("MemoryCards");
                if (cardsElem != null)
                {
                    UnlockAllMemoryCards_Click(null, null);
                    MemoryCardsPanel.Children.Clear();
                    memoryCards.Clear();
                    foreach (var c in cardsElem.Elements("Card"))
                    {
                        AddMemoryCard(
                            (string)c.Attribute("Name") ?? "Entry",
                            (string)c.Attribute("Address") ?? "0x0",
                            (string)c.Attribute("Type") ?? "INT",
                            (string)c.Attribute("Value") ?? "100"
                        );
                    }
                    UpdateMemoryCardCount();
                }

                AddLog($"[PROFILE] Auto-loaded profile for '{exeName}'.");
            }
            catch { }
        }

        private void ToggleVisualFx_Click(object sender, RoutedEventArgs e)
        {
            isVisualFxEnabled = !isVisualFxEnabled;
            VisualFxToggleBtn.Content = isVisualFxEnabled ? "ON" : "OFF";
            VisualFxToggleBtn.Background = (Brush)new BrushConverter().ConvertFrom(isVisualFxEnabled ? "#10B981" : "#EF4444");
            VisualFxToggleBtn.Foreground = isVisualFxEnabled ? (Brush)new BrushConverter().ConvertFrom("#09090B") : Brushes.White;

            if (isVisualFxEnabled)
            {
                ApplyCurrentVisualFx();
                AddLog("[VISUALS FX] DirectX/DWM GPU Post-FX enabled.");
            }
            else
            {
                RestoreDefaultVisualFx();
                AddLog("[VISUALS FX] DirectX/DWM GPU Post-FX disabled. Display restored.");
            }
        }

        private void ApplyVisualPreset_Click(object sender, RoutedEventArgs e)
        {
            if (!(sender is Button btn) || btn.Tag == null) return;
            string preset = btn.Tag.ToString();

            suppressVisualEvents = true;
            try
            {
                SldVisBright.Value = 0.0;
                SldVisContrast.Value = 1.0;
                SldVisSat.Value = 1.0;
                SldVisGamma.Value = 1.0;
                SldVisHue.Value = 0.0;
                SldVisTemp.Value = 0.0;
                SldVisTint.Value = 0.0;
                SldVisExposure.Value = 1.0;
                SldVisShadowLift.Value = 0.0;
                SldVisBloom.Value = 0.0;
                SldVisChromatic.Value = 0.0;
                SldVisOutline.Value = 0.0;
                SldVisR.Value = 1.0;
                SldVisG.Value = 1.0;
                SldVisB.Value = 1.0;
                ChkVisInvert.IsChecked = false;
                ChkVisGray.IsChecked = false;
                ChkWriteR.IsChecked = true;
                ChkWriteG.IsChecked = true;
                ChkWriteB.IsChecked = true;
                VisualTonemapCombo.SelectedIndex = 0;
                VisualChannelMapCombo.SelectedIndex = 0;
                VisualColorFilterCombo.SelectedIndex = 0;

                if (preset == "VIBRANCE")
                {
                    SldVisSat.Value = 1.65;
                    SldVisContrast.Value = 1.10;
                    SldVisBloom.Value = 0.15;
                }
                else if (preset == "NIGHT")
                {
                    SldVisBright.Value = 0.14;
                    SldVisContrast.Value = 1.15;
                    SldVisGamma.Value = 1.55;
                    SldVisShadowLift.Value = 0.16;
                    SldVisG.Value = 1.15;
                }
                else if (preset == "CONTRAST")
                {
                    SldVisContrast.Value = 1.45;
                    SldVisSat.Value = 1.30;
                    SldVisGamma.Value = 1.15;
                    SldVisOutline.Value = 0.45;
                }
                else if (preset == "ACES_HDR")
                {
                    VisualTonemapCombo.SelectedIndex = 1;
                    SldVisExposure.Value = 1.45;
                    SldVisContrast.Value = 1.15;
                    SldVisSat.Value = 1.25;
                    SldVisBloom.Value = 0.30;
                }
                else if (preset == "THERMAL")
                {
                    SldVisContrast.Value = 1.35;
                    SldVisSat.Value = 1.80;
                    SldVisR.Value = 1.45;
                    SldVisG.Value = 0.90;
                    SldVisB.Value = 0.55;
                    SldVisTemp.Value = 0.55;
                }
                else if (preset == "GRAY")
                {
                    ChkVisGray.IsChecked = true;
                    SldVisContrast.Value = 1.20;
                }
                else if (preset == "CYBERPUNK")
                {
                    VisualTonemapCombo.SelectedIndex = 4;
                    SldVisExposure.Value = 1.25;
                    SldVisSat.Value = 1.55;
                    SldVisHue.Value = -15.0;
                    SldVisTint.Value = 0.45;
                    SldVisChromatic.Value = 0.55;
                    SldVisB.Value = 1.20;
                }
                else if (preset == "SEPIA")
                {
                    VisualColorFilterCombo.SelectedIndex = 1;
                    SldVisContrast.Value = 1.10;
                    SldVisTemp.Value = 0.25;
                }
            }
            finally
            {
                suppressVisualEvents = false;
            }

            UpdateVisualLabels();

            if (preset == "NORMAL")
            {
                if (isVisualFxEnabled) ToggleVisualFx_Click(null, null);
                else RestoreDefaultVisualFx();
            }
            else
            {
                if (!isVisualFxEnabled)
                {
                    ToggleVisualFx_Click(null, null);
                }
                else
                {
                    ApplyCurrentVisualFx();
                }
                AddLog($"[VISUALS FX] Preset applied: {preset}");
            }
        }

        private void VisualSlider_ValueChanged(object sender, RoutedPropertyChangedEventArgs<double> e)
        {
            if (suppressVisualEvents || !IsLoaded) return;
            UpdateVisualLabels();
            if (isVisualFxEnabled) ApplyCurrentVisualFx();
        }

        private void VisualCheck_Changed(object sender, RoutedEventArgs e)
        {
            if (suppressVisualEvents || !IsLoaded) return;
            if (isVisualFxEnabled) ApplyCurrentVisualFx();
            UpdateVulkanSharedConfig();
        }

        private void VisualCombo_Changed(object sender, SelectionChangedEventArgs e)
        {
            if (suppressVisualEvents || !IsLoaded) return;
            if (isVisualFxEnabled) ApplyCurrentVisualFx();
        }

        private void UpdateVisualLabels()
        {
            if (TxtVisBright == null || TxtVisContrast == null || TxtVisSat == null || TxtVisGamma == null ||
                TxtVisR == null || TxtVisG == null || TxtVisB == null || TxtVisHue == null ||
                TxtVisTemp == null || TxtVisTint == null || TxtVisExposure == null ||
                TxtVisShadowLift == null || TxtVisBloom == null || TxtVisChromatic == null || TxtVisOutline == null) return;
            var ic = CultureInfo.InvariantCulture;
            TxtVisBright.Text = SldVisBright.Value.ToString("0.00", ic);
            TxtVisContrast.Text = SldVisContrast.Value.ToString("0.00", ic);
            TxtVisSat.Text = SldVisSat.Value.ToString("0.00", ic);
            TxtVisGamma.Text = SldVisGamma.Value.ToString("0.00", ic);
            TxtVisHue.Text = $"{(int)Math.Round(SldVisHue.Value)}°";
            TxtVisTemp.Text = SldVisTemp.Value.ToString("0.00", ic);
            TxtVisTint.Text = SldVisTint.Value.ToString("0.00", ic);
            TxtVisExposure.Text = SldVisExposure.Value.ToString("0.00", ic);
            TxtVisShadowLift.Text = SldVisShadowLift.Value.ToString("0.00", ic);
            TxtVisBloom.Text = SldVisBloom.Value.ToString("0.00", ic);
            TxtVisChromatic.Text = SldVisChromatic.Value.ToString("0.00", ic);
            TxtVisOutline.Text = SldVisOutline.Value.ToString("0.00", ic);
            TxtVisR.Text = SldVisR.Value.ToString("0.00", ic);
            TxtVisG.Text = SldVisG.Value.ToString("0.00", ic);
            TxtVisB.Text = SldVisB.Value.ToString("0.00", ic);
        }

        private static float[] Multiply5x5(float[] a, float[] b)
        {
            float[] r = new float[25];
            for (int row = 0; row < 5; row++)
            {
                for (int col = 0; col < 5; col++)
                {
                    float sum = 0f;
                    for (int k = 0; k < 5; k++) sum += a[row * 5 + k] * b[k * 5 + col];
                    r[row * 5 + col] = sum;
                }
            }
            return r;
        }

        private static float[] BuildHueMatrix(double degrees)
        {
            double rad = degrees * Math.PI / 180.0;
            float cosA = (float)Math.Cos(rad);
            float sinA = (float)Math.Sin(rad);
            const float lumR = 0.213f, lumG = 0.715f, lumB = 0.072f;
            return new float[25]
            {
                lumR + cosA * (1 - lumR) + sinA * (-lumR),         lumG + cosA * (-lumG) + sinA * (-lumG),           lumB + cosA * (-lumB) + sinA * (1 - lumB), 0f, 0f,
                lumR + cosA * (-lumR) + sinA * (0.143f),           lumG + cosA * (1 - lumG) + sinA * (0.140f),       lumB + cosA * (-lumB) + sinA * (-0.283f),  0f, 0f,
                lumR + cosA * (-lumR) + sinA * (-(1 - lumR)),      lumG + cosA * (-lumG) + sinA * (lumG),            lumB + cosA * (1 - lumB) + sinA * (lumB),  0f, 0f,
                0f, 0f, 0f, 1f, 0f,
                0f, 0f, 0f, 0f, 1f
            };
        }

        private static float[] BuildColorFilterMatrix(string filterTag)
        {
            switch (filterTag)
            {
                case "SEPIA":
                    return new float[25] { 0.393f, 0.349f, 0.272f, 0f, 0f, 0.769f, 0.686f, 0.534f, 0f, 0f, 0.189f, 0.168f, 0.131f, 0f, 0f, 0f, 0f, 0f, 1f, 0f, 0f, 0f, 0f, 0f, 1f };
                case "PROTANOPIA":
                    return new float[25] { 0.567f, 0.558f, 0.000f, 0f, 0f, 0.433f, 0.442f, 0.242f, 0f, 0f, 0.000f, 0.000f, 0.758f, 0f, 0f, 0f, 0f, 0f, 1f, 0f, 0f, 0f, 0f, 0f, 1f };
                case "DEUTERANOPIA":
                    return new float[25] { 0.625f, 0.700f, 0.000f, 0f, 0f, 0.375f, 0.300f, 0.300f, 0f, 0f, 0.000f, 0.000f, 0.700f, 0f, 0f, 0f, 0f, 0f, 1f, 0f, 0f, 0f, 0f, 0f, 1f };
                case "TRITANOPIA":
                    return new float[25] { 0.950f, 0.000f, 0.000f, 0f, 0f, 0.050f, 0.433f, 0.475f, 0f, 0f, 0.000f, 0.567f, 0.525f, 0f, 0f, 0f, 0f, 0f, 1f, 0f, 0f, 0f, 0f, 0f, 1f };
                default:
                    return new float[25] { 1f, 0f, 0f, 0f, 0f, 0f, 1f, 0f, 0f, 0f, 0f, 0f, 1f, 0f, 0f, 0f, 0f, 0f, 1f, 0f, 0f, 0f, 0f, 0f, 1f };
            }
        }

        private static float[] BuildChannelMapMatrix(string mapTag)
        {
            int[] idx = { 0, 1, 2 };
            if (mapTag == "BGR") idx = new[] { 2, 1, 0 };
            else if (mapTag == "GRB") idx = new[] { 1, 0, 2 };
            else if (mapTag == "RBG") idx = new[] { 0, 2, 1 };
            else if (mapTag == "BRG") idx = new[] { 2, 0, 1 };
            else if (mapTag == "GBR") idx = new[] { 1, 2, 0 };

            float[] m = new float[25];
            m[idx[0] * 5 + 0] = 1f;
            m[idx[1] * 5 + 1] = 1f;
            m[idx[2] * 5 + 2] = 1f;
            m[18] = 1f;
            m[24] = 1f;
            return m;
        }

        private void ApplyCurrentVisualFx()
        {
            try
            {
                if (!magInitialized)
                {
                    magInitialized = MagInitialize();
                }

                float bright = (float)SldVisBright.Value;
                float contrast = (float)SldVisContrast.Value;
                float sat = (ChkVisGray.IsChecked == true) ? 0.0f : (float)SldVisSat.Value;
                float temp = (float)SldVisTemp.Value;
                float tint = (float)SldVisTint.Value;
                float chromatic = (float)SldVisChromatic.Value;
                float outline = (float)SldVisOutline.Value;
                float gainR = (float)SldVisR.Value * (1.0f + temp * 0.25f + tint * 0.12f + chromatic * 0.14f) * (ChkWriteR.IsChecked == true ? 1f : 0f);
                float gainG = (float)SldVisG.Value * (1.0f - tint * 0.18f - chromatic * 0.05f) * (ChkWriteG.IsChecked == true ? 1f : 0f);
                float gainB = (float)SldVisB.Value * (1.0f - temp * 0.25f + tint * 0.12f + chromatic * 0.12f) * (ChkWriteB.IsChecked == true ? 1f : 0f);
                bool invert = ChkVisInvert.IsChecked == true;

                float effectiveContrast = contrast * (1.0f + outline * 0.35f);
                float rw = 0.2126f, gw = 0.7152f, bw = 0.0722f;
                float sr = (1.0f - sat) * rw;
                float sg = (1.0f - sat) * gw;
                float sb = (1.0f - sat) * bw;

                float sign = invert ? -1.0f : 1.0f;
                float invOffset = invert ? 1.0f : 0.0f;
                float t = (0.5f * (1.0f - effectiveContrast) + bright) * sign + invOffset;

                float[] baseM = new float[25]
                {
                    (sr + sat) * effectiveContrast * sign, sr * effectiveContrast * sign,         sr * effectiveContrast * sign,         0f, 0f,
                    sg * effectiveContrast * sign,         (sg + sat) * effectiveContrast * sign, sg * effectiveContrast * sign,         0f, 0f,
                    sb * effectiveContrast * sign,         sb * effectiveContrast * sign,         (sb + sat) * effectiveContrast * sign, 0f, 0f,
                    0f,                                    0f,                                    0f,                                    1f, 0f,
                    t,                                     t,                                     t,                                     0f, 1f
                };

                float[] m = baseM;
                if (Math.Abs(SldVisHue.Value) > 0.5)
                {
                    m = Multiply5x5(m, BuildHueMatrix(SldVisHue.Value));
                }

                string filterTag = (VisualColorFilterCombo?.SelectedItem as ComboBoxItem)?.Tag?.ToString() ?? "NONE";
                if (filterTag != "NONE")
                {
                    m = Multiply5x5(m, BuildColorFilterMatrix(filterTag));
                }

                string mapTag = (VisualChannelMapCombo?.SelectedItem as ComboBoxItem)?.Tag?.ToString() ?? "RGB";
                if (mapTag != "RGB")
                {
                    m = Multiply5x5(m, BuildChannelMapMatrix(mapTag));
                }

                float[] gainM = new float[25]
                {
                    gainR, 0f, 0f, 0f, 0f,
                    0f, gainG, 0f, 0f, 0f,
                    0f, 0f, gainB, 0f, 0f,
                    0f, 0f, 0f, 1f, 0f,
                    0f, 0f, 0f, 0f, 1f
                };
                m = Multiply5x5(m, gainM);

                if (magInitialized)
                {
                    var effect = new MAGCOLOREFFECT { transform = m };
                    MagSetFullscreenColorEffect(ref effect);
                }

                string tonemapOp = (VisualTonemapCombo?.SelectedItem as ComboBoxItem)?.Tag?.ToString() ?? "LINEAR";
                ApplyHardwareLut((float)SldVisGamma.Value, tonemapOp, (float)SldVisExposure.Value, (float)SldVisShadowLift.Value, (float)SldVisBloom.Value, outline);
                UpdateMatrixPreview(m);
                UpdateVulkanUniformsPreview(tonemapOp);
            }
            catch (Exception ex)
            {
                AddLog($"[VISUALS FX ERROR] {ex.Message}");
            }
        }

        private static double Uncharted2Curve(double x)
        {
            const double A = 0.15, B = 0.50, C = 0.10, D = 0.20, E = 0.02, F = 0.30;
            return ((x * (A * x + C * B) + D * E) / (x * (A * x + B) + D * F)) - E / F;
        }

        private void ApplyHardwareLut(float gamma, string tonemapOp, float exposure, float shadowLift, float bloomLift, float edgeContrast)
        {
            IntPtr hdc = GetDC(IntPtr.Zero);
            if (hdc == IntPtr.Zero) return;
            try
            {
                if (!hasSavedGamma)
                {
                    originalGammaRamp = new GAMMA_RAMP
                    {
                        Red = new ushort[256],
                        Green = new ushort[256],
                        Blue = new ushort[256]
                    };
                    if (GetDeviceGammaRamp(hdc, ref originalGammaRamp))
                    {
                        hasSavedGamma = true;
                    }
                }

                var ramp = new GAMMA_RAMP
                {
                    Red = new ushort[256],
                    Green = new ushort[256],
                    Blue = new ushort[256]
                };

                double invGamma = 1.0 / Math.Max(0.2, gamma);
                double u2White = Uncharted2Curve(11.2);
                for (int i = 0; i < 256; i++)
                {
                    double x = i / 255.0;
                    x = Math.Max(0.0, x + shadowLift * Math.Pow(1.0 - x, 2.0));
                    x *= exposure;

                    if (bloomLift > 0.001 && x > 0.65)
                    {
                        x += (x - 0.65) * bloomLift * 0.85;
                    }

                    if (tonemapOp == "ACES")
                    {
                        x = (x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14);
                    }
                    else if (tonemapOp == "REINHARD")
                    {
                        x = x / (1.0 + x);
                    }
                    else if (tonemapOp == "REINHARD_EXT")
                    {
                        const double maxWhite = 2.0;
                        x = (x * (1.0 + x / (maxWhite * maxWhite))) / (1.0 + x);
                    }
                    else if (tonemapOp == "UNCHARTED2")
                    {
                        x = Uncharted2Curve(x * 2.0) / u2White;
                    }

                    if (edgeContrast > 0.001)
                    {
                        double s = x * x * (3.0 - 2.0 * x);
                        x = x * (1.0 - edgeContrast * 0.45) + s * (edgeContrast * 0.45);
                    }

                    x = Math.Max(0.0, Math.Min(1.0, x));
                    int val = (int)Math.Round(Math.Pow(x, invGamma) * 65535.0);
                    if (val < 0) val = 0;
                    if (val > 65535) val = 65535;
                    ramp.Red[i] = ramp.Green[i] = ramp.Blue[i] = (ushort)val;
                }
                SetDeviceGammaRamp(hdc, ref ramp);
            }
            finally
            {
                ReleaseDC(IntPtr.Zero, hdc);
            }
        }

        [StructLayout(LayoutKind.Sequential, Pack = 1)]
        private struct NullShiftVulkanSharedConfig
        {
            public uint magic;
            public uint enabled;
            public uint featFillModeNonSolid;
            public uint featWideLines;
            public uint featDepthClamp;
            public uint featDepthBiasClamp;
            public uint featSamplerAnisotropy;
            public uint featSampleRateShading;
            public uint featLogicOp;
            public uint featAlphaToOne;
            public int polygonMode;
            public int cullMode;
            public int frontFace;
            public float lineWidth;
            public int depthClampMode;
            public int depthTestMode;
            public int depthWriteMode;
            public uint rasterizerDiscard;
            public uint depthBiasEnable;
            public float depthBiasConstant;
            public float depthBiasSlope;
            public uint colorWriteMask;
            public int logicOpMode;
            public uint sampleShadingEnable;
            public float minSampleShading;
            public uint alphaToCoverage;
            public uint liveApiFlags;
            public uint liveDrawCalls;
        }

        private void ToggleVulkanLayer_Click(object sender, RoutedEventArgs e)
        {
            if (!isVulkanLayerEnabled)
            {
                if (RegisterVulkanLayer())
                {
                    isVulkanLayerEnabled = true;
                    VulkanLayerToggleBtn.Content = "VULKAN: ON";
                    VulkanLayerToggleBtn.Background = (Brush)new BrushConverter().ConvertFrom("#10B981");
                    VulkanLayerToggleBtn.Foreground = (Brush)new BrushConverter().ConvertFrom("#09090B");
                    UpdateGfxBridgeStatusText();
                    UpdateVulkanSharedConfig();
                    AddLog("[VULKAN LAYER] VK_LAYER_NULLSHIFT_override registered and active.");
                }
            }
            else
            {
                UnregisterVulkanLayer();
                isVulkanLayerEnabled = false;
                VulkanLayerToggleBtn.Content = "VULKAN: OFF";
                VulkanLayerToggleBtn.Background = (Brush)new BrushConverter().ConvertFrom("#EF4444");
                VulkanLayerToggleBtn.Foreground = Brushes.White;
                UpdateGfxBridgeStatusText();
                AddLog("[VULKAN LAYER] VK_LAYER_NULLSHIFT_override unregistered.");
            }
        }

        private void PollLiveGfxTelemetry()
        {
            if (!isDx9ProxyActive && !isVulkanLayerEnabled) return;
            if (isDx9ProxyActive && attachedGfxPid > 0)
            {
                bool exited = false;
                try
                {
                    using (var proc = Process.GetProcessById(attachedGfxPid))
                    {
                        if (proc.HasExited) exited = true;
                    }
                }
                catch
                {
                    exited = true;
                }
                if (exited)
                {
                    string oldTarget = deployedDx9ProxyPath;
                    attachedGfxPid = 0;
                    deployedDx9ProxyPath = null;
                    isDx9ProxyActive = false;
                    UpdateGfxBridgeStatusText();
                    AddLog($"[LIVE HOOK] Target app closed ({oldTarget}) — auto-detached.");
                    return;
                }
            }

            if (vulkanConfigMmf == null || TxtVulkanLayerStatus == null || VisualTab.Visibility != Visibility.Visible) return;
            try
            {
                using (var acc = vulkanConfigMmf.CreateViewAccessor(0, Marshal.SizeOf(typeof(NullShiftVulkanSharedConfig))))
                {
                    acc.Read(0, out NullShiftVulkanSharedConfig live);
                    var apis = new List<string>();
                    if ((live.liveApiFlags & 2u) != 0) apis.Add("DX11");
                    if ((live.liveApiFlags & 1u) != 0) apis.Add("DX9");
                    if ((live.liveApiFlags & 4u) != 0) apis.Add("OpenGL");
                    if ((live.liveApiFlags & 16u) != 0) apis.Add("Vulkan");
                    if ((live.liveApiFlags & 8u) != 0) apis.Add("DX12");
                    string api = apis.Count > 0 ? string.Join("+", apis) : "SCANNING";
                    string vk = isVulkanLayerEnabled ? "Vulkan: ON" : "Vulkan: OFF";
                    string targetTxt = !string.IsNullOrEmpty(deployedDx9ProxyPath) ? $" ({deployedDx9ProxyPath})" : "";
                    TxtVulkanLayerStatus.Text = $"{vk}  |  {api} LIVE{targetTxt} — {live.liveDrawCalls} draws";
                }
            }
            catch { }
        }

        private void UpdateGfxBridgeStatusText()
        {
            if (TxtVulkanLayerStatus == null) return;
            string vk = isVulkanLayerEnabled ? "Vulkan: ON" : "Vulkan: OFF";
            string dx9 = isDx9ProxyActive && !string.IsNullOrEmpty(deployedDx9ProxyPath)
                ? $"Live Hook: ATTACHED ({deployedDx9ProxyPath})"
                : "Live Hook: Not attached";
            TxtVulkanLayerStatus.Text = $"{vk}  |  {dx9}";
        }

        private static bool IsExe64Bit(string exePath)
        {
            using (var fs = new FileStream(exePath, FileMode.Open, FileAccess.Read, FileShare.ReadWrite))
            using (var br = new BinaryReader(fs))
            {
                fs.Seek(0x3C, SeekOrigin.Begin);
                int peOffset = br.ReadInt32();
                fs.Seek(peOffset + 4, SeekOrigin.Begin);
                ushort machine = br.ReadUInt16();
                return machine == 0x8664;
            }
        }

        private static void ApplyLowIntegrityLabel(IntPtr handle)
        {
            IntPtr sd = IntPtr.Zero;
            try
            {
                if (ConvertStringSecurityDescriptorToSecurityDescriptor("S:(ML;;NW;;;LW)", 1u, out sd, out _))
                {
                    if (GetSecurityDescriptorSacl(sd, out bool present, out IntPtr sacl, out _) && present)
                    {
                        SetSecurityInfo(handle, 6, 0x00000010u, IntPtr.Zero, IntPtr.Zero, IntPtr.Zero, sacl);
                    }
                }
            }
            catch { }
            finally
            {
                if (sd != IntPtr.Zero) LocalFree(sd);
            }
        }

        private void EnsureGfxSharedMemory()
        {
            if (vulkanConfigMmf == null)
            {
                int size = Marshal.SizeOf(typeof(NullShiftVulkanSharedConfig));
                try
                {
                    var sec = new MemoryMappedFileSecurity();
                    sec.AddAccessRule(new System.Security.AccessControl.AccessRule<MemoryMappedFileRights>(
                        new System.Security.Principal.SecurityIdentifier(System.Security.Principal.WellKnownSidType.WorldSid, null),
                        MemoryMappedFileRights.FullControl,
                        System.Security.AccessControl.AccessControlType.Allow));
                    vulkanConfigMmf = MemoryMappedFile.CreateOrOpen("Local\\NullShiftVulkanConfig", size, MemoryMappedFileAccess.ReadWrite, MemoryMappedFileOptions.None, sec, HandleInheritability.None);
                    ApplyLowIntegrityLabel(vulkanConfigMmf.SafeMemoryMappedFileHandle.DangerousGetHandle());
                }
                catch
                {
                    vulkanConfigMmf = MemoryMappedFile.CreateOrOpen("Local\\NullShiftVulkanConfig", size);
                }
            }
        }

        private static string TryGetProcessExePath(Process proc)
        {
            IntPtr hProc = IntPtr.Zero;
            try
            {
                hProc = OpenProcess(0x1000u, false, proc.Id);
                if (hProc == IntPtr.Zero) return null;
                var sb = new System.Text.StringBuilder(1024);
                int size = sb.Capacity;
                if (QueryFullProcessImageName(hProc, 0, sb, ref size))
                {
                    return sb.ToString();
                }
            }
            catch { }
            finally
            {
                if (hProc != IntPtr.Zero) CloseHandle(hProc);
            }
            return null;
        }

        private static int DetectProcessGfxApiMask(int pid)
        {
            IntPtr hProc = IntPtr.Zero;
            int mask = 0;
            try
            {
                hProc = OpenProcess(0x0410u, false, pid);
                if (hProc == IntPtr.Zero) return 0;
                IntPtr[] mods = new IntPtr[512];
                if (!EnumProcessModulesEx(hProc, mods, (uint)(mods.Length * IntPtr.Size), out uint needed, 0x03u)) return 0;
                int count = Math.Min(mods.Length, (int)(needed / IntPtr.Size));
                var sb = new System.Text.StringBuilder(260);
                for (int i = 0; i < count; i++)
                {
                    sb.Clear();
                    if (GetModuleBaseName(hProc, mods[i], sb, (uint)sb.Capacity) > 0)
                    {
                        string mod = sb.ToString();
                        if (string.Equals(mod, "d3d9.dll", StringComparison.OrdinalIgnoreCase)) mask |= 1;
                        else if (string.Equals(mod, "d3d11.dll", StringComparison.OrdinalIgnoreCase)) mask |= 2;
                        else if (string.Equals(mod, "vulkan-1.dll", StringComparison.OrdinalIgnoreCase)) mask |= 4;
                        else if (string.Equals(mod, "opengl32.dll", StringComparison.OrdinalIgnoreCase)) mask |= 8;
                        else if (string.Equals(mod, "d3d12.dll", StringComparison.OrdinalIgnoreCase)) mask |= 16;
                    }
                }
            }
            catch { }
            finally
            {
                if (hProc != IntPtr.Zero) CloseHandle(hProc);
            }
            return mask;
        }

        private static bool ExtractEmbeddedTo(string resourceName, string destPath)
        {
            using (Stream stream = Assembly.GetExecutingAssembly().GetManifestResourceStream(resourceName))
            {
                if (stream == null) return false;
                if (File.Exists(destPath) && new FileInfo(destPath).Length == stream.Length) return true;
                try
                {
                    using (var fs = new FileStream(destPath, FileMode.Create, FileAccess.Write, FileShare.Read))
                    {
                        stream.CopyTo(fs);
                    }
                    return true;
                }
                catch
                {
                    return File.Exists(destPath);
                }
            }
        }

        private static bool InjectDll64(int pid, string dllPath)
        {
            IntPtr hProc = OpenProcess(0x001F0FFFu, false, pid);
            if (hProc == IntPtr.Zero) return false;
            IntPtr remoteMem = IntPtr.Zero;
            try
            {
                byte[] bytes = System.Text.Encoding.Unicode.GetBytes(dllPath + "\0");
                remoteMem = VirtualAllocEx(hProc, IntPtr.Zero, (uint)bytes.Length, 0x3000u, 0x04u);
                if (remoteMem == IntPtr.Zero) return false;
                if (!WriteProcessMemory(hProc, remoteMem, bytes, (uint)bytes.Length, out _)) return false;
                IntPtr loadLib = GetProcAddress(GetModuleHandle("kernel32.dll"), "LoadLibraryW");
                if (loadLib == IntPtr.Zero) return false;
                IntPtr hThread = CreateRemoteThread(hProc, IntPtr.Zero, 0, loadLib, remoteMem, 0, out _);
                if (hThread == IntPtr.Zero) return false;
                WaitForSingleObject(hThread, 5000);
                CloseHandle(hThread);
                return true;
            }
            finally
            {
                if (remoteMem != IntPtr.Zero) VirtualFreeEx(hProc, remoteMem, 0, 0x8000u);
                CloseHandle(hProc);
            }
        }

        private void AttachLiveDx9Process(int pid, string exeName, bool is64)
        {
            try
            {
                string liveDir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "NullShift", "DX9Live");
                Directory.CreateDirectory(liveDir);

                string dllRes = is64 ? "MenuUI.Resources.nullshift_d3d9_x64.dll" : "MenuUI.Resources.nullshift_d3d9_x86.dll";
                string dllPath = Path.Combine(liveDir, is64 ? "nullshift_gfx_v181_x64.dll" : "nullshift_gfx_v181_x86.dll");
                if (!ExtractEmbeddedTo(dllRes, dllPath))
                {
                    AddLog($"[DX9 LIVE ERROR] Embedded resource {dllRes} missing.");
                    return;
                }

                EnsureGfxSharedMemory();
                isDx9ProxyActive = true;
                UpdateVulkanSharedConfig();

                string injRes = is64 ? "MenuUI.Resources.nullshift_inject_x64.exe" : "MenuUI.Resources.nullshift_inject_x86.exe";
                string injPath = Path.Combine(liveDir, is64 ? "nullshift_inject_x64.exe" : "nullshift_inject_x86.exe");
                if (!ExtractEmbeddedTo(injRes, injPath))
                {
                    isDx9ProxyActive = false;
                    AddLog($"[DX11/9 LIVE ERROR] Embedded injector {injRes} missing.");
                    return;
                }

                int exitCode = -1;
                var psi = new ProcessStartInfo
                {
                    FileName = injPath,
                    Arguments = $"{pid} \"{dllPath}\"",
                    UseShellExecute = false,
                    CreateNoWindow = true
                };
                using (var proc = Process.Start(psi))
                {
                    proc.WaitForExit(6000);
                    exitCode = proc.ExitCode;
                }

                if (exitCode == 0)
                {
                    attachedGfxPid = pid;
                    deployedDx9ProxyPath = $"{exeName} (PID {pid})";
                    UpdateGfxBridgeStatusText();
                    AddLog($"[LIVE HOOK] Attached to {exeName} (PID {pid}, {(is64 ? "x64" : "x86")}) — live overrides active!");
                }
                else
                {
                    isDx9ProxyActive = false;
                    string reason = exitCode == 3 ? "OpenProcess denied (anti-cheat / protected process)" :
                                    exitCode == 6 ? "CreateRemoteThread failed" : $"code {exitCode}";
                    TxtVulkanLayerStatus.Text = $"Attach failed: {reason}";
                    AddLog($"[DX11/9 LIVE ERROR] Failed to attach to {exeName} (PID {pid}, {(is64 ? "x64" : "x86")}): {reason}.");
                }
            }
            catch (Exception ex)
            {
                AddLog($"[DX9 LIVE ERROR] {ex.Message}");
            }
        }

        private void InstallDx9Proxy_Click(object sender, RoutedEventArgs e)
        {
            try
            {
                GfxProcessListPanel.Children.Clear();
                var runningList = new List<Tuple<bool, int, string, string, int, bool>>();
                int selfPid = Process.GetCurrentProcess().Id;
                string winDir = Environment.GetFolderPath(Environment.SpecialFolder.Windows);

                foreach (var p in Process.GetProcesses())
                {
                    try
                    {
                        if (p.Id == selfPid || p.MainWindowHandle == IntPtr.Zero) continue;
                        string exePath = TryGetProcessExePath(p);
                        if (string.IsNullOrEmpty(exePath) || !File.Exists(exePath)) continue;
                        if (exePath.StartsWith(winDir, StringComparison.OrdinalIgnoreCase)) continue;

                        bool is64 = IsExe64Bit(exePath);
                        int apiMask = DetectProcessGfxApiMask(p.Id);
                        bool hasDx = (apiMask & 27) != 0;
                        string exeName = Path.GetFileName(exePath);
                        string title = string.IsNullOrWhiteSpace(p.MainWindowTitle) ? exeName : p.MainWindowTitle;
                        if (title.Length > 34) title = title.Substring(0, 34) + "...";
                        runningList.Add(Tuple.Create(hasDx, apiMask, exeName, title, p.Id, is64));
                    }
                    catch { }
                    finally { try { p.Dispose(); } catch { } }
                }

                runningList.Sort((a, b) =>
                {
                    int cmp = b.Item1.CompareTo(a.Item1);
                    return cmp != 0 ? cmp : string.Compare(a.Item3, b.Item3, StringComparison.OrdinalIgnoreCase);
                });

                if (runningList.Count == 0)
                {
                    GfxProcessListPanel.Children.Add(new TextBlock
                    {
                        Text = "No running desktop apps detected.",
                        Foreground = (Brush)TryFindResource("TextMuted") ?? Brushes.Gray,
                        FontSize = 11,
                        Margin = new Thickness(6, 8, 6, 8)
                    });
                }
                else
                {
                    var bc = new BrushConverter();
                    foreach (var entry in runningList)
                    {
                        bool hasDx = entry.Item1;
                        int apiMask = entry.Item2;
                        string exeName = entry.Item3;
                        string title = entry.Item4;
                        int pid = entry.Item5;
                        bool is64 = entry.Item6;

                        string badgeText = ((apiMask & 8) != 0) ? "OPENGL" : (((apiMask & 16) != 0) ? "DX12" : (((apiMask & 3) == 3) ? "DX11+9" : (((apiMask & 2) != 0) ? "DX11" : (((apiMask & 1) != 0) ? "DX9" : (((apiMask & 4) != 0) ? "VULKAN" : "APP")))));
                        string badgeBg = hasDx ? "#122B24" : ((apiMask & 4) != 0 ? "#2A1F0E" : "#1E1E24");
                        string badgeFg = hasDx ? "#10B981" : ((apiMask & 4) != 0 ? "#F59E0B" : "#A1A1AA");

                        var rowGrid = new Grid();
                        rowGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
                        rowGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(1, GridUnitType.Star) });
                        rowGrid.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });

                        var badge = new Border
                        {
                            Background = (Brush)bc.ConvertFrom(badgeBg),
                            CornerRadius = new CornerRadius(4),
                            Padding = new Thickness(5, 2, 5, 2),
                            Margin = new Thickness(0, 0, 8, 0),
                            VerticalAlignment = VerticalAlignment.Center,
                            Child = new TextBlock
                            {
                                Text = badgeText,
                                Foreground = (Brush)bc.ConvertFrom(badgeFg),
                                FontFamily = new FontFamily("Consolas"),
                                FontSize = 9.5,
                                FontWeight = FontWeights.Bold
                            }
                        };
                        Grid.SetColumn(badge, 0);
                        rowGrid.Children.Add(badge);

                        var infoStack = new StackPanel { VerticalAlignment = VerticalAlignment.Center };
                        infoStack.Children.Add(new TextBlock
                        {
                            Text = exeName,
                            Foreground = (Brush)TryFindResource("TextPrimary") ?? Brushes.White,
                            FontSize = 11,
                            FontWeight = FontWeights.SemiBold,
                            TextTrimming = TextTrimming.CharacterEllipsis
                        });
                        infoStack.Children.Add(new TextBlock
                        {
                            Text = title,
                            Foreground = (Brush)TryFindResource("TextMuted") ?? Brushes.Gray,
                            FontSize = 9.5,
                            TextTrimming = TextTrimming.CharacterEllipsis
                        });
                        Grid.SetColumn(infoStack, 1);
                        rowGrid.Children.Add(infoStack);

                        var archTxt = new TextBlock
                        {
                            Text = is64 ? "x64" : "x86",
                            Foreground = (Brush)TryFindResource("TextMuted") ?? Brushes.Gray,
                            FontFamily = new FontFamily("Consolas"),
                            FontSize = 9.5,
                            VerticalAlignment = VerticalAlignment.Center,
                            Margin = new Thickness(8, 0, 0, 0)
                        };
                        Grid.SetColumn(archTxt, 2);
                        rowGrid.Children.Add(archTxt);

                        var itemBtn = new Button
                        {
                            Content = rowGrid,
                            HorizontalContentAlignment = HorizontalAlignment.Stretch,
                            Background = Brushes.Transparent,
                            Padding = new Thickness(8, 6, 8, 6),
                            Margin = new Thickness(0, 0, 0, 3),
                            Cursor = Cursors.Hand
                        };
                        itemBtn.Click += (s2, e2) =>
                        {
                            GfxProcessPopup.IsOpen = false;
                            AttachLiveDx9Process(pid, exeName, is64);
                        };
                        GfxProcessListPanel.Children.Add(itemBtn);
                    }
                }

                GfxProcessPopup.IsOpen = true;
            }
            catch (Exception ex)
            {
                AddLog($"[LIVE HOOK ERROR] {ex.Message}");
            }
        }

        private void RemoveDx9Proxy_Click(object sender, RoutedEventArgs e)
        {
            try
            {
                if (vulkanConfigMmf != null)
                {
                    var detachCfg = new NullShiftVulkanSharedConfig { magic = 0x4E53564Bu, enabled = 2u };
                    using (var acc = vulkanConfigMmf.CreateViewAccessor(0, Marshal.SizeOf(typeof(NullShiftVulkanSharedConfig))))
                    {
                        acc.Write(0, ref detachCfg);
                    }
                }

                string oldProxy = RegGet("LastDx9ProxyPath", "");
                if (!string.IsNullOrEmpty(oldProxy) && File.Exists(oldProxy))
                {
                    try
                    {
                        File.Delete(oldProxy);
                        RegSet("LastDx9ProxyPath", "");
                    }
                    catch { }
                }

                attachedGfxPid = 0;
                deployedDx9ProxyPath = null;
                isDx9ProxyActive = false;
                UpdateGfxBridgeStatusText();
                AddLog("[LIVE HOOK] Detached cleanly. Original GPU render states restored.");
            }
            catch (Exception ex)
            {
                AddLog($"[LIVE HOOK ERROR] {ex.Message}");
            }
        }

        private void SetQuickToggleBtnStyle(Button btn, bool active)
        {
            if (btn == null) return;
            var bc = new BrushConverter();
            btn.Content = active ? "ON" : "OFF";
            btn.Background = (Brush)bc.ConvertFrom(active ? "#10B981" : "#EF4444");
            btn.Foreground = active ? (Brush)bc.ConvertFrom("#09090B") : Brushes.White;
        }

        private void SyncGfxQuickToggleButtons()
        {
            SetQuickToggleBtnStyle(BtnGfxWireframe, GetComboIntTag(VkPolygonModeCombo, -1) == 1);
            SetQuickToggleBtnStyle(BtnGfxSeeThrough, GetComboIntTag(VkDepthTestCombo, 0) == 2);
            SetQuickToggleBtnStyle(BtnGfxNoDepthWrite, GetComboIntTag(VkDepthWriteCombo, 0) == 2);
            SetQuickToggleBtnStyle(BtnGfxNoCull, GetComboIntTag(VkCullModeCombo, -1) == 0);
            SetQuickToggleBtnStyle(BtnGfxDepthBias, ChkVkDepthBias?.IsChecked == true);
            SetQuickToggleBtnStyle(BtnGfxHideGeo, ChkVkRastDiscard?.IsChecked == true);
        }

        private void ToggleGfxWireframe_Click(object sender, RoutedEventArgs e)
        {
            bool nextOn = GetComboIntTag(VkPolygonModeCombo, -1) != 1;
            VkPolygonModeCombo.SelectedIndex = nextOn ? 2 : 0;
            SyncGfxQuickToggleButtons();
        }

        private void ToggleGfxSeeThrough_Click(object sender, RoutedEventArgs e)
        {
            bool nextOn = GetComboIntTag(VkDepthTestCombo, 0) != 2;
            VkDepthTestCombo.SelectedIndex = nextOn ? 2 : 0;
            SyncGfxQuickToggleButtons();
        }

        private void ToggleGfxNoDepthWrite_Click(object sender, RoutedEventArgs e)
        {
            bool nextOn = GetComboIntTag(VkDepthWriteCombo, 0) != 2;
            VkDepthWriteCombo.SelectedIndex = nextOn ? 2 : 0;
            SyncGfxQuickToggleButtons();
        }

        private void ToggleGfxNoCull_Click(object sender, RoutedEventArgs e)
        {
            bool nextOn = GetComboIntTag(VkCullModeCombo, -1) != 0;
            VkCullModeCombo.SelectedIndex = nextOn ? 1 : 0;
            SyncGfxQuickToggleButtons();
        }

        private void ToggleGfxDepthBias_Click(object sender, RoutedEventArgs e)
        {
            ChkVkDepthBias.IsChecked = !(ChkVkDepthBias.IsChecked == true);
            SyncGfxQuickToggleButtons();
        }

        private void ToggleGfxHideGeo_Click(object sender, RoutedEventArgs e)
        {
            ChkVkRastDiscard.IsChecked = !(ChkVkRastDiscard.IsChecked == true);
            SyncGfxQuickToggleButtons();
        }

        private bool RegisterVulkanLayer()
        {
            try
            {
                string layerDir = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "NullShift", "VulkanLayer");
                Directory.CreateDirectory(layerDir);
                string dllPath = Path.Combine(layerDir, "nullshift_vk_layer.dll");
                vulkanLayerManifestPath = Path.Combine(layerDir, "nullshift_vk_layer.json");

                using (Stream stream = Assembly.GetExecutingAssembly().GetManifestResourceStream("MenuUI.Resources.nullshift_vk_layer.dll"))
                {
                    if (stream == null)
                    {
                        AddLog("[VULKAN LAYER ERROR] Embedded nullshift_vk_layer.dll not found.");
                        return false;
                    }
                    if (!File.Exists(dllPath) || new FileInfo(dllPath).Length != stream.Length)
                    {
                        using (var fs = new FileStream(dllPath, FileMode.Create, FileAccess.Write, FileShare.Read))
                        {
                            stream.CopyTo(fs);
                        }
                    }
                }

                string json =
                    "{\n" +
                    "  \"file_format_version\": \"1.1.2\",\n" +
                    "  \"layer\": {\n" +
                    "    \"name\": \"VK_LAYER_NULLSHIFT_override\",\n" +
                    "    \"type\": \"GLOBAL\",\n" +
                    "    \"library_path\": \".\\\\nullshift_vk_layer.dll\",\n" +
                    "    \"api_version\": \"1.3.290\",\n" +
                    "    \"implementation_version\": \"1\",\n" +
                    "    \"description\": \"NullShift Vulkan Device & Pipeline Override Layer\",\n" +
                    "    \"functions\": {\n" +
                    "      \"vkNegotiateLoaderLayerInterfaceVersion\": \"vkNegotiateLoaderLayerInterfaceVersion\",\n" +
                    "      \"vkGetInstanceProcAddr\": \"vkGetInstanceProcAddr\",\n" +
                    "      \"vkGetDeviceProcAddr\": \"vkGetDeviceProcAddr\"\n" +
                    "    },\n" +
                    "    \"disable_environment\": {\n" +
                    "      \"DISABLE_NULLSHIFT_VK_LAYER\": \"1\"\n" +
                    "    }\n" +
                    "  }\n" +
                    "}\n";
                File.WriteAllText(vulkanLayerManifestPath, json, System.Text.Encoding.UTF8);

                using (var key = Registry.CurrentUser.CreateSubKey(@"SOFTWARE\Khronos\Vulkan\ImplicitLayers"))
                {
                    key?.SetValue(vulkanLayerManifestPath, 0, RegistryValueKind.DWord);
                }

                EnsureGfxSharedMemory();
                return true;
            }
            catch (Exception ex)
            {
                AddLog($"[VULKAN LAYER ERROR] {ex.Message}");
                return false;
            }
        }

        private void UnregisterVulkanLayer(bool forceCloseMmf = false)
        {
            try
            {
                if (vulkanConfigMmf != null && (forceCloseMmf || !isDx9ProxyActive))
                {
                    try
                    {
                        var empty = new NullShiftVulkanSharedConfig { magic = 0x4E53564Bu, enabled = forceCloseMmf ? 2u : 0u };
                        using (var acc = vulkanConfigMmf.CreateViewAccessor(0, Marshal.SizeOf(typeof(NullShiftVulkanSharedConfig))))
                        {
                            acc.Write(0, ref empty);
                        }
                        if (forceCloseMmf && isDx9ProxyActive) Thread.Sleep(180);
                    }
                    catch { }
                    try { vulkanConfigMmf.Dispose(); } catch { }
                    vulkanConfigMmf = null;
                }

                if (string.IsNullOrEmpty(vulkanLayerManifestPath))
                {
                    vulkanLayerManifestPath = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "NullShift", "VulkanLayer", "nullshift_vk_layer.json");
                }

                using (var key = Registry.CurrentUser.OpenSubKey(@"SOFTWARE\Khronos\Vulkan\ImplicitLayers", true))
                {
                    if (key != null && key.GetValue(vulkanLayerManifestPath) != null)
                    {
                        key.DeleteValue(vulkanLayerManifestPath, false);
                    }
                }
            }
            catch { }
        }

        private static int GetComboIntTag(ComboBox cb, int fallback)
        {
            if (cb?.SelectedItem is ComboBoxItem item && item.Tag != null && int.TryParse(item.Tag.ToString(), out int val))
            {
                return val;
            }
            return fallback;
        }

        private void VulkanConfig_Changed(object sender, RoutedEventArgs e)
        {
            if (suppressVisualEvents || !IsLoaded) return;
            SyncGfxQuickToggleButtons();
            UpdateVulkanSharedConfig();
        }

        private void VulkanCombo_Changed(object sender, SelectionChangedEventArgs e)
        {
            if (suppressVisualEvents || !IsLoaded) return;
            SyncGfxQuickToggleButtons();
            UpdateVulkanSharedConfig();
        }

        private void VulkanSlider_ValueChanged(object sender, RoutedPropertyChangedEventArgs<double> e)
        {
            if (suppressVisualEvents || !IsLoaded) return;
            if (TxtVkLineWidth != null)
            {
                TxtVkLineWidth.Text = SldVkLineWidth.Value.ToString("0.0", CultureInfo.InvariantCulture);
            }
            UpdateVulkanSharedConfig();
        }

        private void UpdateVulkanSharedConfig()
        {
            if ((!isVulkanLayerEnabled && !isDx9ProxyActive) || vulkanConfigMmf == null) return;
            try
            {
                uint mask = 0x08u;
                if (ChkWriteR?.IsChecked == true) mask |= 0x01u;
                if (ChkWriteG?.IsChecked == true) mask |= 0x02u;
                if (ChkWriteB?.IsChecked == true) mask |= 0x04u;

                var cfg = new NullShiftVulkanSharedConfig
                {
                    magic = 0x4E53564Bu,
                    enabled = 1u,
                    featFillModeNonSolid = ChkVkFillNonSolid?.IsChecked == true ? 1u : 0u,
                    featWideLines = ChkVkWideLines?.IsChecked == true ? 1u : 0u,
                    featDepthClamp = ChkVkDepthClamp?.IsChecked == true ? 1u : 0u,
                    featDepthBiasClamp = ChkVkDepthBiasClamp?.IsChecked == true ? 1u : 0u,
                    featSamplerAnisotropy = ChkVkAnisotropy?.IsChecked == true ? 1u : 0u,
                    featSampleRateShading = ChkVkSampleShading?.IsChecked == true ? 1u : 0u,
                    featLogicOp = ChkVkLogicOp?.IsChecked == true ? 1u : 0u,
                    featAlphaToOne = ChkVkAlphaToOne?.IsChecked == true ? 1u : 0u,
                    polygonMode = GetComboIntTag(VkPolygonModeCombo, -1),
                    cullMode = GetComboIntTag(VkCullModeCombo, -1),
                    frontFace = GetComboIntTag(VkFrontFaceCombo, -1),
                    lineWidth = SldVkLineWidth != null ? (float)SldVkLineWidth.Value : 1.0f,
                    depthClampMode = GetComboIntTag(VkDepthClampCombo, 0),
                    depthTestMode = GetComboIntTag(VkDepthTestCombo, 0),
                    depthWriteMode = GetComboIntTag(VkDepthWriteCombo, 0),
                    rasterizerDiscard = ChkVkRastDiscard?.IsChecked == true ? 1u : 0u,
                    depthBiasEnable = ChkVkDepthBias?.IsChecked == true ? 1u : 0u,
                    depthBiasConstant = 1.25f,
                    depthBiasSlope = 1.75f,
                    colorWriteMask = mask,
                    logicOpMode = GetComboIntTag(VkLogicOpCombo, -1),
                    sampleShadingEnable = ChkVkMsaaShading?.IsChecked == true ? 1u : 0u,
                    minSampleShading = 1.0f,
                    alphaToCoverage = ChkVkAlphaToCov?.IsChecked == true ? 1u : 0u
                };

                using (var acc = vulkanConfigMmf.CreateViewAccessor(0, Marshal.SizeOf(typeof(NullShiftVulkanSharedConfig))))
                {
                    acc.Read(0, out NullShiftVulkanSharedConfig prev);
                    cfg.liveApiFlags = prev.liveApiFlags;
                    cfg.liveDrawCalls = prev.liveDrawCalls;
                    acc.Write(0, ref cfg);
                }
            }
            catch { }
        }

        private void UpdateVulkanUniformsPreview(string tonemapOp)
        {
            if (TxtVulkanUniforms == null) return;
            var ic = CultureInfo.InvariantCulture;
            string rM = ChkWriteR.IsChecked == true ? "1" : "0";
            string gM = ChkWriteG.IsChecked == true ? "1" : "0";
            string bM = ChkWriteB.IsChecked == true ? "1" : "0";
            TxtVulkanUniforms.Text =
                $"tonemap_op  : {tonemapOp}\n" +
                $"hdr_exposure: {SldVisExposure.Value.ToString("0.00", ic)}\n" +
                $"bloom_lift  : {SldVisBloom.Value.ToString("0.00", ic)}\n" +
                $"chromatic   : {SldVisChromatic.Value.ToString("0.00", ic)}\n" +
                $"write_mask  : R{rM} G{gM} B{bM}";
        }

        private void RestoreDefaultVisualFx()
        {
            try
            {
                float[] identity = new float[25]
                {
                    1f, 0f, 0f, 0f, 0f,
                    0f, 1f, 0f, 0f, 0f,
                    0f, 0f, 1f, 0f, 0f,
                    0f, 0f, 0f, 1f, 0f,
                    0f, 0f, 0f, 0f, 1f
                };

                if (magInitialized)
                {
                    var effect = new MAGCOLOREFFECT { transform = identity };
                    MagSetFullscreenColorEffect(ref effect);
                    MagUninitialize();
                    magInitialized = false;
                }

                if (hasSavedGamma)
                {
                    IntPtr hdc = GetDC(IntPtr.Zero);
                    if (hdc != IntPtr.Zero)
                    {
                        try { SetDeviceGammaRamp(hdc, ref originalGammaRamp); }
                        finally { ReleaseDC(IntPtr.Zero, hdc); }
                    }
                }

                UpdateMatrixPreview(identity);
            }
            catch { }
        }

        private void UpdateMatrixPreview(float[] m)
        {
            if (TxtVisualMatrix == null || m == null || m.Length < 25) return;
            var ic = CultureInfo.InvariantCulture;
            TxtVisualMatrix.Text =
                $"[ {m[0].ToString("0.00", ic),5} {m[1].ToString("0.00", ic),5} {m[2].ToString("0.00", ic),5} {m[3].ToString("0.00", ic),5} {m[4].ToString("0.00", ic),5} ]\n" +
                $"[ {m[5].ToString("0.00", ic),5} {m[6].ToString("0.00", ic),5} {m[7].ToString("0.00", ic),5} {m[8].ToString("0.00", ic),5} {m[9].ToString("0.00", ic),5} ]\n" +
                $"[ {m[10].ToString("0.00", ic),5} {m[11].ToString("0.00", ic),5} {m[12].ToString("0.00", ic),5} {m[13].ToString("0.00", ic),5} {m[14].ToString("0.00", ic),5} ]\n" +
                $"[ {m[15].ToString("0.00", ic),5} {m[16].ToString("0.00", ic),5} {m[17].ToString("0.00", ic),5} {m[18].ToString("0.00", ic),5} {m[19].ToString("0.00", ic),5} ]\n" +
                $"[ {m[20].ToString("0.00", ic),5} {m[21].ToString("0.00", ic),5} {m[22].ToString("0.00", ic),5} {m[23].ToString("0.00", ic),5} {m[24].ToString("0.00", ic),5} ]";
        }
    }
}
