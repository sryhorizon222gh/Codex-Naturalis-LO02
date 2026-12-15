using System;
using System.IO;
using System.IO.Compression;
using System.Diagnostics;
using System.Reflection;
using System.Windows.Forms;
[assembly: AssemblyTitle("Canopy Transects")]
[assembly: AssemblyVersion("1.2.0.1")]
[assembly: AssemblyInformationalVersion("1.2-beta.1")]

class Portable {
    [STAThread]
    static int Main(string[] args) {
        string dir = Path.Combine(Path.GetTempPath(), "Canopy-" + Guid.NewGuid().ToString("N"));
        try {
            Directory.CreateDirectory(dir);
            using (var stream = Assembly.GetExecutingAssembly().GetManifestResourceStream("game.zip"))
            using (var zip = new ZipArchive(stream, ZipArchiveMode.Read))
                zip.ExtractToDirectory(dir);
            string root = Path.Combine(dir, "Canopy-Transects-V1.2-beta.1-win64");
            var info = new ProcessStartInfo(Path.Combine(root, "canopy_gui.exe"));
            info.WorkingDirectory = root;
            info.UseShellExecute = false;
            if (args.Length == 1 && (args[0] == "--board" || args[0] == "--check" || args[0] == "--safety"))
                info.Arguments = args[0];
            using (var game = Process.Start(info)) {
                game.WaitForExit();
                return game.ExitCode;
            }
        } catch (Exception e) {
            MessageBox.Show(e.Message, "Canopy Transects", MessageBoxButtons.OK, MessageBoxIcon.Error);
            return 1;
        } finally {
            try { Directory.Delete(dir, true); }
            catch (IOException) {}
            catch (UnauthorizedAccessException) {}
        }
    }
}
