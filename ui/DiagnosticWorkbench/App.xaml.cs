using System.Windows;

namespace DiagnosticWorkbench;

public partial class App : Application
{
    private void Application_Startup(object sender, StartupEventArgs e)
    {
        var window = new MainWindow();
        if (e.Args.Length > 0)
        {
            window.LoadLog(e.Args[0]);
        }

        window.Show();
    }
}

