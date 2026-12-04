using System;
using System.Drawing;
using System.IO;
using System.Windows.Forms;

namespace ScanAndPdfArranger
{
    public sealed class MainForm : Form
    {
        private readonly ListView pagesList;
        private readonly ImageList thumbnails;
        private readonly ToolStripStatusLabel statusLabel;
        private int pageCount;

        public MainForm()
        {
            Text = "Scan and Pdf Arranger";
            StartPosition = FormStartPosition.CenterScreen;
            MinimumSize = new Size(760, 500);
            Size = new Size(1000, 680);
            Font = new Font("Segoe UI", 9F);
            BackColor = SystemColors.Control;

            var header = new Panel { Dock = DockStyle.Top, Height = 66, Padding = new Padding(16, 10, 16, 8) };
            var title = new Label
            {
                Text = "Scan and Pdf Arranger",
                AutoSize = true,
                Font = new Font("Segoe UI Semibold", 16F, FontStyle.Bold),
                Location = new Point(14, 8)
            };
            var subtitle = new Label
            {
                Text = "Scan documents, arrange pages, and create PDF files",
                AutoSize = true,
                ForeColor = Color.DimGray,
                Location = new Point(16, 38)
            };
            header.Controls.Add(title);
            header.Controls.Add(subtitle);

            var toolbar = new FlowLayoutPanel
            {
                Dock = DockStyle.Top,
                Height = 48,
                Padding = new Padding(12, 7, 8, 4),
                WrapContents = false
            };
            toolbar.Controls.Add(CreateButton("Add images", AddImages));
            toolbar.Controls.Add(CreateButton("Remove page", RemovePage));
            toolbar.Controls.Add(CreateButton("Move up", delegate { MovePage(-1); }));
            toolbar.Controls.Add(CreateButton("Move down", delegate { MovePage(1); }));

            thumbnails = new ImageList
            {
                ImageSize = new Size(112, 142),
                ColorDepth = ColorDepth.Depth32Bit
            };
            pagesList = new ListView
            {
                Dock = DockStyle.Fill,
                View = View.LargeIcon,
                LargeImageList = thumbnails,
                MultiSelect = false,
                HideSelection = false,
                BackColor = Color.White,
                BorderStyle = BorderStyle.FixedSingle,
                LabelWrap = true
            };
            pagesList.SelectedIndexChanged += delegate { UpdateStatus(); };

            var content = new Panel { Dock = DockStyle.Fill, Padding = new Padding(12, 4, 12, 10) };
            content.Controls.Add(pagesList);

            var status = new StatusStrip();
            statusLabel = new ToolStripStatusLabel("Ready");
            status.Items.Add(statusLabel);

            Controls.Add(content);
            Controls.Add(toolbar);
            Controls.Add(header);
            Controls.Add(status);
            UpdateStatus();
        }

        private static Button CreateButton(string text, EventHandler handler)
        {
            var button = new Button
            {
                Text = text,
                AutoSize = true,
                Height = 30,
                Margin = new Padding(0, 0, 8, 0),
                Padding = new Padding(8, 2, 8, 2)
            };
            button.Click += handler;
            return button;
        }

        private void AddImages(object sender, EventArgs e)
        {
            using (var dialog = new OpenFileDialog())
            {
                dialog.Title = "Add images to document";
                dialog.Filter = "Image files|*.jpg;*.jpeg;*.png;*.bmp;*.tif;*.tiff|All files|*.*";
                dialog.Multiselect = true;
                if (dialog.ShowDialog(this) != DialogResult.OK) return;

                foreach (string file in dialog.FileNames)
                {
                    try
                    {
                        using (var source = Image.FromFile(file))
                        using (var thumbnail = new Bitmap(source))
                        {
                            thumbnails.Images.Add(CreateThumbnail(thumbnail));
                        }
                        var item = new ListViewItem(Path.GetFileName(file), pageCount.ToString())
                        {
                            Tag = file
                        };
                        pagesList.Items.Add(item);
                        pageCount++;
                    }
                    catch (Exception ex)
                    {
                        MessageBox.Show(this, "Could not load " + Path.GetFileName(file) + ":\n" + ex.Message,
                            "Import error", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                    }
                }
                UpdateStatus();
            }
        }

        private static Image CreateThumbnail(Image source)
        {
            var result = new Bitmap(112, 142);
            using (Graphics graphics = Graphics.FromImage(result))
            {
                graphics.Clear(Color.WhiteSmoke);
                graphics.DrawImage(source, new Rectangle(4, 4, 104, 134));
            }
            return result;
        }

        private void RemovePage(object sender, EventArgs e)
        {
            if (pagesList.SelectedItems.Count == 0) return;
            int index = pagesList.SelectedIndices[0];
            pagesList.Items.RemoveAt(index);
            thumbnails.Images.RemoveAt(index);
            ReindexPages();
            UpdateStatus();
        }

        private void MovePage(int offset)
        {
            if (pagesList.SelectedItems.Count == 0) return;
            int index = pagesList.SelectedIndices[0];
            int target = index + offset;
            if (target < 0 || target >= pagesList.Items.Count) return;

            ListViewItem current = pagesList.Items[index];
            ListViewItem other = pagesList.Items[target];
            string currentKey = current.ImageKey;
            string otherKey = other.ImageKey;
            string currentText = current.Text;
            string otherText = other.Text;
            object currentTag = current.Tag;
            object otherTag = other.Tag;

            current.Text = otherText;
            current.Tag = otherTag;
            current.ImageKey = otherKey;
            other.Text = currentText;
            other.Tag = currentTag;
            other.ImageKey = currentKey;
            pagesList.Items[target].Selected = true;
            UpdateStatus();
        }

        private void ReindexPages()
        {
            for (int i = 0; i < pagesList.Items.Count; i++)
                pagesList.Items[i].ImageIndex = i;
        }

        private void UpdateStatus()
        {
            int selected = pagesList == null ? 0 : pagesList.SelectedItems.Count;
            int count = pagesList == null ? 0 : pagesList.Items.Count;
            statusLabel.Text = count + " page(s)" + (selected > 0 ? " | 1 selected" : "");
        }
    }
}
