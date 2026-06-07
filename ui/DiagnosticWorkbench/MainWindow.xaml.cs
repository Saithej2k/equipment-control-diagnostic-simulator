using System.Windows;
using Microsoft.Win32;

namespace DiagnosticWorkbench;

public partial class MainWindow : Window
{
    private readonly DiagnosticViewModel viewModel = new();

    public MainWindow()
    {
        InitializeComponent();
        DataContext = viewModel;
    }

    public void LoadLog(string path)
    {
        viewModel.LoadLog(path);
    }

    private void OpenLog_Click(object sender, RoutedEventArgs e)
    {
        var dialog = new OpenFileDialog
        {
            Filter = "Event logs (*.jsonl)|*.jsonl|All files (*.*)|*.*",
            CheckFileExists = true
        };

        if (dialog.ShowDialog(this) == true)
        {
            viewModel.LoadLog(dialog.FileName);
        }
    }

    private void Refresh_Click(object sender, RoutedEventArgs e)
    {
        viewModel.Refresh();
    }
}

