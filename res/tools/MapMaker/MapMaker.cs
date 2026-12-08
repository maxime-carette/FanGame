// MapMaker - editeur de fond de carte facon Donjon Mystere
// Compile avec le csc de .NET Framework 4 (C# 5) : voir build.bat
using System;
using System.Collections.Generic;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Imaging;
using System.IO;
using System.Runtime.InteropServices;
using System.Text;
using System.Windows.Forms;

namespace MapMaker
{
    // ------------------------------------------------------------------
    // Planche de tuiles (format des rips "SilverDeoxys563")
    // ------------------------------------------------------------------
    class Tileset
    {
        public const int GRID_LINE = unchecked((int)0xFF80FFFF);
        public const int BG = unchecked((int)0xFF008080);

        public string Path;
        public Bitmap Sheet;
        public int[] LineX, LineY;   // bord gauche / haut (ligne de grille) de chaque cellule
        public int T;                // taille d'une tuile (24)
        public int Cols, Rows;
        public Bitmap[,] Tiles;      // null = cellule vide
        public int[,] Legend;        // [row, offset 0..2] -> masque 3x3 (bits), -1 = pas d'entree

        // Colonnes de depart de chaque groupe de 3 colonnes dans la planche
        public static readonly int[] WallGroups = { 3, 6, 9 };
        public static readonly int[] GroundGroups = { 12, 15, 18 };
        public static readonly int[] WaterGroups = { 24 };
        public const int SparkleGroup = 27;
        public const int WaterGroup = 24;

        public Rectangle CellRect(int c, int r)
        {
            return new Rectangle(LineX[c] + 1, LineY[r] + 1, T, T);
        }

        public static Tileset Load(string path)
        {
            Tileset ts = new Tileset();
            ts.Path = path;
            using (Bitmap raw = new Bitmap(path))
            {
                ts.Sheet = new Bitmap(raw.Width, raw.Height, PixelFormat.Format32bppArgb);
                using (Graphics g = Graphics.FromImage(ts.Sheet)) g.DrawImage(raw, 0, 0, raw.Width, raw.Height);
            }
            int w = ts.Sheet.Width, h = ts.Sheet.Height;
            int[] px = GetPixels(ts.Sheet);

            List<int> ys = new List<int>();
            for (int y = 0; y < h; y++)
            {
                int n = 0;
                for (int x = 0; x < w; x++) if (px[y * w + x] == GRID_LINE) n++;
                if (n > w * 0.3) ys.Add(y);
            }
            List<int> xs = new List<int>();
            for (int x = 0; x < w; x++)
            {
                int n = 0;
                for (int y = 0; y < h; y++) if (px[y * w + x] == GRID_LINE) n++;
                if (n > h * 0.3) xs.Add(x);
            }
            if (xs.Count < 2 || ys.Count < 2)
                throw new Exception("Impossible de trouver la grille (lignes cyan #80FFFF) dans la planche.");

            ts.T = xs[1] - xs[0] - 1;
            int pitch = ts.T + 1;
            // la derniere colonne / ligne a une bordure d'une autre couleur : on l'ajoute si elle tient
            if (xs[xs.Count - 1] + pitch + 1 <= w) xs.Add(xs[xs.Count - 1] + pitch);
            if (ys[ys.Count - 1] + pitch + 1 <= h) ys.Add(ys[ys.Count - 1] + pitch);
            ts.LineX = new int[xs.Count - 1];
            for (int i = 0; i < ts.LineX.Length; i++) ts.LineX[i] = xs[i];
            ts.LineY = new int[ys.Count - 1];
            for (int i = 0; i < ts.LineY.Length; i++) ts.LineY[i] = ys[i];
            ts.Cols = ts.LineX.Length;
            ts.Rows = ts.LineY.Length;

            ts.Tiles = new Bitmap[ts.Cols, ts.Rows];
            for (int c = 3; c < ts.Cols; c++)
                for (int r = 0; r < ts.Rows; r++)
                {
                    Rectangle rc = ts.CellRect(c, r);
                    bool empty = true;
                    for (int y = rc.Top; y < rc.Bottom && empty; y++)
                        for (int x = rc.Left; x < rc.Right; x++)
                            if (px[y * w + x] != BG) { empty = false; break; }
                    if (empty) continue;
                    Bitmap b = ts.Sheet.Clone(rc, PixelFormat.Format32bppArgb);
                    if (c >= SparkleGroup && c < SparkleGroup + 3) b.MakeTransparent(Color.FromArgb(255, 0, 255));
                    ts.Tiles[c, r] = b;
                }

            // Legende : chaque cellule = 3x3 blocs. noir = voisin identique, blanc = la tuile, fond = different
            ts.Legend = new int[ts.Rows, 3];
            int blk = ts.T / 3;
            for (int r = 0; r < ts.Rows; r++)
                for (int o = 0; o < 3; o++)
                {
                    ts.Legend[r, o] = -1;
                    Rectangle rc = ts.CellRect(o, r);
                    Color center = Color.FromArgb(px[(rc.Top + blk + blk / 2) * w + rc.Left + blk + blk / 2]);
                    if (!(center.R > 200 && center.G > 200 && center.B > 200)) continue;
                    int mask = 0;
                    for (int by = 0; by < 3; by++)
                        for (int bx = 0; bx < 3; bx++)
                        {
                            if (bx == 1 && by == 1) continue;
                            Color p = Color.FromArgb(px[(rc.Top + by * blk + blk / 2) * w + rc.Left + bx * blk + blk / 2]);
                            if (p.R < 40 && p.G < 40 && p.B < 40) mask |= 1 << (by * 3 + bx);
                        }
                    ts.Legend[r, o] = AutoTile.Normalize(mask);
                }
            return ts;
        }

        static int[] GetPixels(Bitmap b)
        {
            BitmapData d = b.LockBits(new Rectangle(0, 0, b.Width, b.Height), ImageLockMode.ReadOnly, PixelFormat.Format32bppArgb);
            int[] px = new int[b.Width * b.Height];
            for (int y = 0; y < b.Height; y++)
                Marshal.Copy(new IntPtr(d.Scan0.ToInt64() + (long)y * d.Stride), px, y * b.Width, b.Width);
            b.UnlockBits(d);
            return px;
        }
    }

    // ------------------------------------------------------------------
    // Auto-tuilage (masques 3x3 a 8 voisins)
    // ------------------------------------------------------------------
    static class AutoTile
    {
        // bits : index = by*3+bx (0..8, 4 = centre)
        const int NW = 1 << 0, N = 1 << 1, NE = 1 << 2, W = 1 << 3, E = 1 << 5, SW = 1 << 6, S = 1 << 7, SE = 1 << 8;
        const int CARD = N | W | E | S;

        public static int Normalize(int m)
        {
            if ((m & N) == 0 || (m & W) == 0) m &= ~NW;
            if ((m & N) == 0 || (m & E) == 0) m &= ~NE;
            if ((m & S) == 0 || (m & W) == 0) m &= ~SW;
            if ((m & S) == 0 || (m & E) == 0) m &= ~SE;
            return m;
        }

        static int Bits(int v)
        {
            int n = 0;
            while (v != 0) { n += v & 1; v >>= 1; }
            return n;
        }

        public static int Score(int a, int b)
        {
            int d = a ^ b;
            return Bits(d & CARD) * 10 + Bits(d & ~CARD);
        }
    }

    // ------------------------------------------------------------------
    // Carte
    // ------------------------------------------------------------------
    class MapData
    {
        public const byte WALL = 0, GROUND = 1, WATER = 2;
        public int W, H, Seed;
        public byte[] Terr;
        public byte[] Src;   // planche utilisee par chaque case (index dans Sets)
        public int[] Ov;     // tuile forcee : Id(planche, c, r), -1 = auto
        public List<string> Sets = new List<string>(); // chemins des planches (relatifs a res)

        public static int Id(int set, int c, int r) { return set * 1000000 + c * 1000 + r; }
        public static int IdSet(int id) { return id / 1000000; }
        public static int IdC(int id) { return id / 1000 % 1000; }
        public static int IdR(int id) { return id % 1000; }

        const string SRC_CHARS = "0123456789abcdefghijklmnopqrstuvwxyz";

        public MapData(int w, int h, byte fill)
        {
            W = w; H = h; Seed = new Random().Next(1, 999999);
            Terr = new byte[w * h];
            Src = new byte[w * h];
            Ov = new int[w * h];
            for (int i = 0; i < Terr.Length; i++) { Terr[i] = fill; Ov[i] = -1; }
        }

        public MapData Clone()
        {
            MapData m = (MapData)MemberwiseClone();
            m.Terr = (byte[])Terr.Clone();
            m.Src = (byte[])Src.Clone();
            m.Ov = (int[])Ov.Clone();
            m.Sets = new List<string>(Sets);
            return m;
        }

        public bool In(int x, int y) { return x >= 0 && y >= 0 && x < W && y < H; }
        public byte T(int x, int y) { return In(x, y) ? Terr[y * W + x] : WALL; }

        // Index de la planche dans Sets (ajoutee si besoin)
        public int SetIndex(string rel)
        {
            for (int i = 0; i < Sets.Count; i++)
                if (string.Equals(Sets[i], rel, StringComparison.OrdinalIgnoreCase)) return i;
            if (Sets.Count >= SRC_CHARS.Length) throw new Exception("Trop de planches differentes dans une carte (max " + SRC_CHARS.Length + ").");
            Sets.Add(rel);
            return Sets.Count - 1;
        }

        public MapData Resized(int w, int h, byte fill, int fillSet)
        {
            MapData m = new MapData(w, h, fill);
            m.Seed = Seed;
            m.Sets = new List<string>(Sets);
            for (int i = 0; i < m.Src.Length; i++) m.Src[i] = (byte)fillSet;
            for (int y = 0; y < Math.Min(h, H); y++)
                for (int x = 0; x < Math.Min(w, W); x++)
                {
                    m.Terr[y * w + x] = Terr[y * W + x];
                    m.Src[y * w + x] = Src[y * W + x];
                    m.Ov[y * w + x] = Ov[y * W + x];
                }
            return m;
        }

        static bool Same(byte center, byte other)
        {
            if (center == GROUND) return other == GROUND || other == WATER; // "treat Water as Ground"
            return center == other;
        }

        static uint Hash(int x, int y, int seed)
        {
            uint h = (uint)(x * 73856093) ^ (uint)(y * 19349663) ^ (uint)(seed * 83492791);
            h ^= h >> 13; h *= 0x5bd1e995; h ^= h >> 15;
            return h;
        }

        // Renvoie Id(planche, c, r) ou -1. getSet(i) donne la planche chargee (ou null)
        public int Resolve(Func<int, Tileset> getSet, int x, int y)
        {
            int i = y * W + x;
            if (Ov[i] >= 0) return Ov[i];
            int set = Src[i];
            Tileset ts = getSet(set);
            if (ts == null) return -1;
            byte t = Terr[i];
            int mask = 0;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++)
                {
                    if (dx == 0 && dy == 0) continue;
                    if (Same(t, T(x + dx, y + dy))) mask |= 1 << ((dy + 1) * 3 + dx + 1);
                }
            mask = AutoTile.Normalize(mask);

            int[] groups = t == WALL ? Tileset.WallGroups : t == GROUND ? Tileset.GroundGroups : Tileset.WaterGroups;
            int baseCol = groups[0];
            int best = int.MaxValue;
            List<int> bestCells = new List<int>();
            for (int r = 0; r < ts.Rows; r++)
                for (int o = 0; o < 3; o++)
                {
                    int lm = ts.Legend[r, o];
                    if (lm < 0 || baseCol + o >= ts.Cols || ts.Tiles[baseCol + o, r] == null) continue;
                    int s = AutoTile.Score(mask, lm);
                    if (s < best) { best = s; bestCells.Clear(); }
                    if (s == best) bestCells.Add(o * 1000 + r);
                }
            if (bestCells.Count == 0) return -1;

            // candidats : tuile de base (poids 6) + variantes "Alt" (poids 1)
            List<int> cand = new List<int>();
            List<int> weight = new List<int>();
            int total = 0;
            foreach (int bc in bestCells)
            {
                int o = bc / 1000, r = bc % 1000;
                for (int gi = 0; gi < groups.Length; gi++)
                {
                    int c = groups[gi] + o;
                    if (c >= ts.Cols || ts.Tiles[c, r] == null) continue;
                    int wgt = gi == 0 ? 6 : 1;
                    cand.Add(Id(set, c, r)); weight.Add(wgt); total += wgt;
                }
            }
            int pick = (int)(Hash(x, y, Seed) % (uint)total);
            for (int k = 0; k < cand.Count; k++)
            {
                pick -= weight[k];
                if (pick < 0) return cand[k];
            }
            return cand[0];
        }

        // Format : le jeu ne lit que "size" et "terrain" ; le reste est pour MapMaker
        public void Save(string file)
        {
            StringBuilder sb = new StringBuilder();
            sb.AppendLine("PMDMAP 2");
            foreach (string s in Sets) sb.AppendLine("tileset " + s);
            sb.AppendLine("size " + W + " " + H);
            sb.AppendLine("seed " + Seed);
            sb.AppendLine("terrain");
            for (int y = 0; y < H; y++)
            {
                for (int x = 0; x < W; x++)
                {
                    byte t = Terr[y * W + x];
                    sb.Append(t == WALL ? '#' : t == GROUND ? '.' : '~');
                }
                sb.AppendLine();
            }
            sb.AppendLine("source");
            for (int y = 0; y < H; y++)
            {
                for (int x = 0; x < W; x++) sb.Append(SRC_CHARS[Src[y * W + x]]);
                sb.AppendLine();
            }
            sb.AppendLine("overrides");
            for (int i = 0; i < Ov.Length; i++)
                if (Ov[i] >= 0)
                    sb.AppendLine((i % W) + " " + (i / W) + " " + IdC(Ov[i]) + " " + IdR(Ov[i]) + " " + IdSet(Ov[i]));
            File.WriteAllText(file, sb.ToString());
        }

        public static MapData Load(string file)
        {
            string[] lines = File.ReadAllLines(file);
            List<string> sets = new List<string>();
            int w = 0, h = 0, seed = 1, li = 0;
            MapData m = null;
            while (li < lines.Length)
            {
                string l = lines[li++].Trim();
                if (l.StartsWith("tileset ")) sets.Add(l.Substring(8));
                else if (l.StartsWith("size ")) { string[] p = l.Split(' '); w = int.Parse(p[1]); h = int.Parse(p[2]); }
                else if (l.StartsWith("seed ")) seed = int.Parse(l.Substring(5));
                else if (l == "terrain")
                {
                    m = new MapData(w, h, WALL);
                    m.Seed = seed;
                    for (int y = 0; y < h; y++)
                    {
                        string row = lines[li++];
                        for (int x = 0; x < w && x < row.Length; x++)
                            m.Terr[y * w + x] = row[x] == '.' ? GROUND : row[x] == '~' ? WATER : WALL;
                    }
                }
                else if (l == "source" && m != null)
                {
                    for (int y = 0; y < h; y++)
                    {
                        string row = lines[li++];
                        for (int x = 0; x < w && x < row.Length; x++)
                            m.Src[y * w + x] = (byte)Math.Max(0, SRC_CHARS.IndexOf(row[x]));
                    }
                }
                else if (l == "overrides" && m != null)
                {
                    while (li < lines.Length)
                    {
                        string[] p = lines[li++].Trim().Split(' ');
                        if (p.Length < 4) continue;
                        int x = int.Parse(p[0]), y = int.Parse(p[1]);
                        int set = p.Length >= 5 ? int.Parse(p[4]) : 0; // version 1 : une seule planche
                        if (m.In(x, y)) m.Ov[y * w + x] = Id(set, int.Parse(p[2]), int.Parse(p[3]));
                    }
                }
            }
            if (m == null) throw new Exception("Fichier de carte invalide.");
            m.Sets = sets;
            return m;
        }
    }

    // ------------------------------------------------------------------
    // UI
    // ------------------------------------------------------------------
    class DBPanel : Panel
    {
        public DBPanel() { DoubleBuffered = true; ResizeRedraw = true; }
    }

    class MainForm : Form
    {
        string baseDir;
        Tileset ts;
        MapData map;
        Bitmap mapBmp;
        string mapFile;

        // pinceau : 0..2 terrain, 3 = tuile manuelle, 4 = gomme (retire la tuile forcee)
        int brush = MapData.GROUND;
        int selTile = -1;
        int tool = 0; // 0 pinceau, 1 rectangle, 2 remplissage
        int zoom = 2;

        List<MapData> undo = new List<MapData>();
        List<MapData> redo = new List<MapData>();

        ComboBox cbStage, cbFill, cbTool;
        NumericUpDown nW, nH, nZoom, nSize;
        CheckBox chkGrid, chkSparkle;
        RadioButton[] brushBtns;
        DBPanel canvas, palette;
        Panel canvasScroll, paletteScroll;
        Label status;

        Point hover = new Point(-1, -1);
        bool dragging;
        Point dragStart;

        public MainForm()
        {
            baseDir = Application.StartupPath;
            Text = "MapMaker - fond de carte Donjon Mystere";
            Width = 1400; Height = 900;
            KeyPreview = true;
            BuildUI();
            RefreshStages();
            if (cbStage.Items.Count > 0) cbStage.SelectedIndex = 0;
            NewMap();
        }

        void BuildUI()
        {
            FlowLayoutPanel top = new FlowLayoutPanel();
            top.Dock = DockStyle.Top; top.Height = 36; top.Padding = new Padding(4);
            top.WrapContents = false;

            top.Controls.Add(Lbl("Planche :"));
            cbStage = new ComboBox(); cbStage.DropDownStyle = ComboBoxStyle.DropDownList; cbStage.Width = 220;
            cbStage.SelectedIndexChanged += delegate { LoadTileset(StagePath(cbStage.SelectedIndex)); };
            top.Controls.Add(cbStage);
            top.Controls.Add(Btn("...", delegate { BrowseTileset(); }, 30));

            top.Controls.Add(Lbl("  Largeur :"));
            nW = Num(1, 500, 30); top.Controls.Add(nW);
            top.Controls.Add(Lbl("Hauteur :"));
            nH = Num(1, 500, 20); top.Controls.Add(nH);
            top.Controls.Add(Lbl("rempli de"));
            cbFill = new ComboBox(); cbFill.DropDownStyle = ComboBoxStyle.DropDownList; cbFill.Width = 70;
            cbFill.Items.AddRange(new object[] { "Mur", "Sol", "Eau" }); cbFill.SelectedIndex = 0;
            top.Controls.Add(cbFill);
            top.Controls.Add(Btn("Nouvelle", delegate { if (Confirm("Creer une nouvelle carte ?")) NewMap(); }, 75));
            top.Controls.Add(Btn("Redimensionner", delegate { PushUndo(); map = map.Resized((int)nW.Value, (int)nH.Value, (byte)cbFill.SelectedIndex, CurSet()); Rebuild(); }, 100));
            top.Controls.Add(Btn("Ouvrir", delegate { OpenMap(); }, 60));
            top.Controls.Add(Btn("Enregistrer", delegate { SaveMap(false); }, 80));
            top.Controls.Add(Btn("Exporter PNG", delegate { ExportPng(); }, 90));
            top.Controls.Add(Btn("Variantes", delegate { PushUndo(); map.Seed = new Random().Next(1, 999999); Rebuild(); }, 70));

            top.Controls.Add(Lbl("  Zoom :"));
            nZoom = Num(1, 6, zoom); nZoom.Width = 40;
            nZoom.ValueChanged += delegate { zoom = (int)nZoom.Value; ResizeCanvas(); };
            top.Controls.Add(nZoom);
            chkGrid = new CheckBox(); chkGrid.Text = "Grille"; chkGrid.Checked = true; chkGrid.AutoSize = true;
            chkGrid.Margin = new Padding(6, 6, 0, 0);
            chkGrid.CheckedChanged += delegate { canvas.Invalidate(); };
            top.Controls.Add(chkGrid);
            chkSparkle = new CheckBox(); chkSparkle.Text = "Reflets eau"; chkSparkle.Checked = true; chkSparkle.AutoSize = true;
            chkSparkle.Margin = new Padding(6, 6, 0, 0);
            chkSparkle.CheckedChanged += delegate { Rebuild(); };
            top.Controls.Add(chkSparkle);

            // Panneau gauche : pinceaux + palette
            Panel left = new Panel(); left.Dock = DockStyle.Left; left.Width = 440;
            FlowLayoutPanel tools = new FlowLayoutPanel(); tools.Dock = DockStyle.Top; tools.Height = 70; tools.Padding = new Padding(4);
            string[] names = { "Mur", "Sol", "Eau", "Tuile (palette)", "Gomme tuile" };
            brushBtns = new RadioButton[names.Length];
            for (int i = 0; i < names.Length; i++)
            {
                RadioButton rb = new RadioButton(); rb.Text = names[i]; rb.AutoSize = true; rb.Appearance = Appearance.Button;
                int idx = i;
                rb.CheckedChanged += delegate { if (rb.Checked) { brush = idx; palette.Invalidate(); } };
                brushBtns[i] = rb; tools.Controls.Add(rb);
            }
            tools.Controls.Add(Lbl("Outil :"));
            cbTool = new ComboBox(); cbTool.DropDownStyle = ComboBoxStyle.DropDownList; cbTool.Width = 100;
            cbTool.Items.AddRange(new object[] { "Pinceau", "Rectangle", "Remplissage" }); cbTool.SelectedIndex = 0;
            cbTool.SelectedIndexChanged += delegate { tool = cbTool.SelectedIndex; };
            tools.Controls.Add(cbTool);
            tools.Controls.Add(Lbl("Taille :"));
            nSize = Num(1, 9, 1); nSize.Width = 40; tools.Controls.Add(nSize);

            Label help = new Label(); help.Dock = DockStyle.Bottom; help.Height = 84; help.Padding = new Padding(4);
            help.Text = "Clic gauche : peindre   |   Clic droit : pipette\r\n" +
                        "Mur / Sol / Eau : les bordures se placent toutes seules.\r\n" +
                        "Tuile : force une tuile precise (clic dans la palette).\r\n" +
                        "On peint avec la planche choisie en haut : on peut en melanger plusieurs.\r\n" +
                        "Ctrl+Z / Ctrl+Y : annuler / retablir   |   1-5 : pinceaux";

            paletteScroll = new Panel(); paletteScroll.Dock = DockStyle.Fill; paletteScroll.AutoScroll = true; paletteScroll.BackColor = Color.FromArgb(0, 128, 128);
            palette = new DBPanel();
            palette.Paint += PalettePaint;
            palette.MouseDown += PaletteClick;
            paletteScroll.Controls.Add(palette);

            left.Controls.Add(paletteScroll);
            left.Controls.Add(help);
            left.Controls.Add(tools);

            canvasScroll = new Panel(); canvasScroll.Dock = DockStyle.Fill; canvasScroll.AutoScroll = true; canvasScroll.BackColor = Color.FromArgb(40, 40, 40);
            canvas = new DBPanel();
            canvas.Paint += CanvasPaint;
            canvas.MouseDown += CanvasDown;
            canvas.MouseMove += CanvasMove;
            canvas.MouseUp += CanvasUp;
            canvas.MouseLeave += delegate { hover = new Point(-1, -1); canvas.Invalidate(); };
            canvasScroll.Controls.Add(canvas);

            status = new Label(); status.Dock = DockStyle.Bottom; status.Height = 22; status.Padding = new Padding(4, 3, 0, 0);

            Controls.Add(canvasScroll);
            Controls.Add(new Splitter() { Dock = DockStyle.Left });
            Controls.Add(left);
            Controls.Add(status);
            Controls.Add(top);

            brushBtns[1].Checked = true;
            KeyDown += OnKey;
        }

        static Label Lbl(string t)
        {
            Label l = new Label(); l.Text = t; l.AutoSize = true; l.Margin = new Padding(3, 7, 0, 0);
            return l;
        }
        static Button Btn(string t, EventHandler h, int w)
        {
            Button b = new Button(); b.Text = t; b.Width = w; b.Height = 26; b.Click += h;
            return b;
        }
        static NumericUpDown Num(int min, int max, int v)
        {
            NumericUpDown n = new NumericUpDown(); n.Minimum = min; n.Maximum = max; n.Value = v; n.Width = 55;
            n.Margin = new Padding(3, 5, 3, 0);
            return n;
        }
        bool Confirm(string msg)
        {
            return MessageBox.Show(this, msg, "MapMaker", MessageBoxButtons.YesNo) == DialogResult.Yes;
        }

        // ---------------- planches ----------------
        List<string> stagePaths = new List<string>();

        void RefreshStages()
        {
            stagePaths.Clear(); cbStage.Items.Clear();
            // Planches : tous les PNG de tools\MapMaker (et sous-dossiers)
            string sd = System.IO.Path.Combine(baseDir, "tools\\MapMaker");
            if (!Directory.Exists(sd)) sd = baseDir;
            foreach (string f in Directory.GetFiles(sd, "*.png", SearchOption.AllDirectories))
            {
                stagePaths.Add(f);
                string n = System.IO.Path.GetFileNameWithoutExtension(f);
                int k = n.LastIndexOf(" - ");
                cbStage.Items.Add(k >= 0 ? n.Substring(k + 3) : n);
            }
        }
        string StagePath(int i) { return i >= 0 && i < stagePaths.Count ? stagePaths[i] : null; }

        void BrowseTileset()
        {
            OpenFileDialog d = new OpenFileDialog(); d.Filter = "Planche PNG|*.png";
            if (d.ShowDialog(this) == DialogResult.OK) LoadTileset(d.FileName);
        }

        // Planches deja chargees, par chemin complet
        Dictionary<string, Tileset> cache = new Dictionary<string, Tileset>(StringComparer.OrdinalIgnoreCase);

        Tileset GetTs(string full)
        {
            Tileset t;
            if (!cache.TryGetValue(full, out t)) { t = Tileset.Load(full); cache[full] = t; }
            return t;
        }

        // Retrouve une planche de la carte : chemin enregistre, sinon meme nom de fichier dans tools\MapMaker
        string FindFull(string rel)
        {
            string full = System.IO.Path.IsPathRooted(rel) ? rel : System.IO.Path.Combine(baseDir, rel);
            if (File.Exists(full)) return full;
            string name = System.IO.Path.GetFileName(rel);
            foreach (string s in stagePaths)
                if (string.Equals(System.IO.Path.GetFileName(s), name, StringComparison.OrdinalIgnoreCase)) return s;
            return null;
        }

        // Planche numero i de la carte (null si introuvable)
        Tileset MapSet(int i)
        {
            if (i >= map.Sets.Count) return null;
            string full = FindFull(map.Sets[i]);
            if (full == null) return null;
            try { return GetTs(full); }
            catch { return null; }
        }

        // Index, dans la carte, de la planche choisie en haut
        int CurSet() { return map.SetIndex(RelPath(ts.Path)); }

        void SelectTileset(string full)
        {
            int idx = stagePaths.FindIndex(s => string.Equals(s, full, StringComparison.OrdinalIgnoreCase));
            if (idx >= 0) { if (idx != cbStage.SelectedIndex) cbStage.SelectedIndex = idx; }
            else LoadTileset(full);
        }

        // Remet les chemins des planches a jour si les fichiers ont ete deplaces ; renvoie celles introuvables
        string FixSets(MapData m)
        {
            string missing = "";
            for (int i = 0; i < m.Sets.Count; i++)
            {
                string full = FindFull(m.Sets[i]);
                if (full != null) m.Sets[i] = RelPath(full);
                else missing += "\r\n" + m.Sets[i];
            }
            return missing;
        }

        void LoadTileset(string path)
        {
            if (path == null) return;
            try
            {
                ts = GetTs(path);
                if (selTile >= 0 && (selTile / 1000 >= ts.Cols || selTile % 1000 >= ts.Rows || ts.Tiles[selTile / 1000, selTile % 1000] == null))
                    selTile = -1;
                Rectangle a = PaletteArea();
                palette.Size = new Size(a.Width * 2, a.Height * 2);
                palette.Invalidate();
                if (map != null) Rebuild();
            }
            catch (Exception ex)
            {
                MessageBox.Show(this, "Erreur de chargement de la planche :\r\n" + ex.Message);
            }
        }

        string RelPath(string p)
        {
            string b = baseDir.TrimEnd('\\') + "\\";
            return p.StartsWith(b, StringComparison.OrdinalIgnoreCase) ? p.Substring(b.Length) : p;
        }

        // ---------------- carte ----------------
        void NewMap()
        {
            map = new MapData((int)nW.Value, (int)nH.Value, (byte)cbFill.SelectedIndex);
            if (ts != null) map.SetIndex(RelPath(ts.Path)); // planche 0 = celle choisie
            mapFile = null;
            undo.Clear(); redo.Clear();
            Rebuild();
        }

        void PushUndo()
        {
            undo.Add(map.Clone());
            if (undo.Count > 200) undo.RemoveAt(0);
            redo.Clear();
        }

        void Undo()
        {
            if (undo.Count == 0) return;
            redo.Add(map); map = undo[undo.Count - 1]; undo.RemoveAt(undo.Count - 1);
            Rebuild();
        }
        void Redo()
        {
            if (redo.Count == 0) return;
            undo.Add(map); map = redo[redo.Count - 1]; redo.RemoveAt(redo.Count - 1);
            Rebuild();
        }

        void Rebuild()
        {
            if (ts == null || map == null) return;
            int T = ts.T;
            if (mapBmp == null || mapBmp.Width != map.W * T || mapBmp.Height != map.H * T)
            {
                if (mapBmp != null) mapBmp.Dispose();
                mapBmp = new Bitmap(map.W * T, map.H * T, PixelFormat.Format32bppArgb);
            }
            Tileset[] sets = new Tileset[map.Sets.Count];
            for (int i = 0; i < sets.Length; i++) sets[i] = MapSet(i);
            Func<int, Tileset> get = i => i < sets.Length ? sets[i] : null;
            using (Graphics g = Graphics.FromImage(mapBmp))
            {
                g.Clear(Color.Black);
                g.InterpolationMode = InterpolationMode.NearestNeighbor;
                for (int y = 0; y < map.H; y++)
                    for (int x = 0; x < map.W; x++)
                    {
                        int id = map.Resolve(get, x, y);
                        if (id < 0) continue;
                        Tileset st = get(MapData.IdSet(id));
                        int c = MapData.IdC(id), r = MapData.IdR(id);
                        if (st == null || c >= st.Cols || r >= st.Rows || st.Tiles[c, r] == null) continue;
                        g.DrawImageUnscaled(st.Tiles[c, r], x * T, y * T);
                        if (chkSparkle.Checked && c >= Tileset.WaterGroup && c < Tileset.WaterGroup + 3)
                        {
                            int sc = c - Tileset.WaterGroup + Tileset.SparkleGroup;
                            if (sc < st.Cols && st.Tiles[sc, r] != null) g.DrawImageUnscaled(st.Tiles[sc, r], x * T, y * T);
                        }
                    }
            }
            nW.Value = map.W; nH.Value = map.H;
            ResizeCanvas();
            UpdateTitle();
        }

        void ResizeCanvas()
        {
            if (map == null || ts == null) return;
            canvas.Size = new Size(map.W * ts.T * zoom, map.H * ts.T * zoom);
            canvas.Invalidate();
        }

        void UpdateTitle()
        {
            Text = "MapMaker - " + (mapFile == null ? "(nouvelle carte)" : System.IO.Path.GetFileName(mapFile)) +
                   " - " + map.W + "x" + map.H;
        }

        // ---------------- dessin ----------------
        void CanvasPaint(object sender, PaintEventArgs e)
        {
            if (mapBmp == null) return;
            Graphics g = e.Graphics;
            g.InterpolationMode = InterpolationMode.NearestNeighbor;
            g.PixelOffsetMode = PixelOffsetMode.Half;
            g.DrawImage(mapBmp, 0, 0, mapBmp.Width * zoom, mapBmp.Height * zoom);
            g.PixelOffsetMode = PixelOffsetMode.Default;
            int cs = ts.T * zoom;
            if (chkGrid.Checked)
            {
                using (Pen p = new Pen(Color.FromArgb(60, 255, 255, 255)))
                {
                    for (int x = 0; x <= map.W; x++) g.DrawLine(p, x * cs, 0, x * cs, map.H * cs);
                    for (int y = 0; y <= map.H; y++) g.DrawLine(p, 0, y * cs, map.W * cs, y * cs);
                }
            }
            if (hover.X >= 0)
            {
                Rectangle r;
                if (dragging && tool == 1) r = CellsRect(dragStart, hover);
                else
                {
                    int s = tool == 0 ? (int)nSize.Value : 1;
                    int h0 = (s - 1) / 2;
                    r = new Rectangle(hover.X - h0, hover.Y - h0, s, s);
                }
                using (Pen p = new Pen(Color.Yellow, 2))
                    g.DrawRectangle(p, r.X * cs, r.Y * cs, r.Width * cs, r.Height * cs);
            }
        }

        static Rectangle CellsRect(Point a, Point b)
        {
            int x0 = Math.Min(a.X, b.X), y0 = Math.Min(a.Y, b.Y);
            return new Rectangle(x0, y0, Math.Abs(a.X - b.X) + 1, Math.Abs(a.Y - b.Y) + 1);
        }

        Rectangle PaletteArea()
        {
            // de la colonne "Walls" a la derniere colonne
            int x0 = ts.LineX[3], y0 = ts.LineY[0];
            int x1 = ts.LineX[ts.Cols - 1] + ts.T + 2, y1 = ts.LineY[ts.Rows - 1] + ts.T + 2;
            return new Rectangle(x0, y0, Math.Min(x1, ts.Sheet.Width) - x0, Math.Min(y1, ts.Sheet.Height) - y0);
        }

        const int PZ = 2; // zoom de la palette

        void PalettePaint(object sender, PaintEventArgs e)
        {
            if (ts == null) return;
            Graphics g = e.Graphics;
            g.InterpolationMode = InterpolationMode.NearestNeighbor;
            g.PixelOffsetMode = PixelOffsetMode.Half;
            Rectangle a = PaletteArea();
            g.DrawImage(ts.Sheet, new Rectangle(0, 0, a.Width * PZ, a.Height * PZ), a, GraphicsUnit.Pixel);
            g.PixelOffsetMode = PixelOffsetMode.Default;
            if (selTile >= 0)
            {
                Rectangle rc = ts.CellRect(selTile / 1000, selTile % 1000);
                using (Pen p = new Pen(brush == 3 ? Color.Red : Color.Gray, 3))
                    g.DrawRectangle(p, (rc.X - a.X) * PZ, (rc.Y - a.Y) * PZ, rc.Width * PZ, rc.Height * PZ);
            }
        }

        void PaletteClick(object sender, MouseEventArgs e)
        {
            if (ts == null) return;
            Rectangle a = PaletteArea();
            int px = e.X / PZ + a.X, py = e.Y / PZ + a.Y;
            for (int c = 3; c < ts.Cols; c++)
                for (int r = 0; r < ts.Rows; r++)
                    if (ts.Tiles[c, r] != null && ts.CellRect(c, r).Contains(px, py))
                    {
                        selTile = c * 1000 + r;
                        brushBtns[3].Checked = true;
                        palette.Invalidate();
                        status.Text = "Tuile selectionnee : colonne " + c + ", ligne " + r;
                        return;
                    }
        }

        // ---------------- edition ----------------
        Point CellAt(int mx, int my)
        {
            int cs = ts.T * zoom;
            return new Point(mx / cs, my / cs);
        }

        bool Apply(int x, int y)
        {
            if (!map.In(x, y)) return false;
            int i = y * map.W + x;
            if (brush <= 2) { map.Terr[i] = (byte)brush; map.Src[i] = (byte)CurSet(); map.Ov[i] = -1; }
            else if (brush == 3) { if (selTile < 0) return false; map.Ov[i] = MapData.Id(CurSet(), selTile / 1000, selTile % 1000); }
            else map.Ov[i] = -1;
            return true;
        }

        void Stamp(Point p)
        {
            int s = (int)nSize.Value, h0 = (s - 1) / 2;
            for (int dy = 0; dy < s; dy++)
                for (int dx = 0; dx < s; dx++)
                    Apply(p.X - h0 + dx, p.Y - h0 + dy);
        }

        void Fill(Point p)
        {
            if (!map.In(p.X, p.Y)) return;
            int start = p.Y * map.W + p.X;
            byte t0 = map.Terr[start], s0 = map.Src[start]; int o0 = map.Ov[start];
            bool[] seen = new bool[map.Terr.Length];
            Stack<int> st = new Stack<int>();
            st.Push(start); seen[start] = true;
            List<int> cells = new List<int>();
            while (st.Count > 0)
            {
                int i = st.Pop(); cells.Add(i);
                int x = i % map.W, y = i / map.W;
                int[] nb = { x - 1, y, x + 1, y, x, y - 1, x, y + 1 };
                for (int k = 0; k < 8; k += 2)
                {
                    int nx = nb[k], ny = nb[k + 1];
                    if (!map.In(nx, ny)) continue;
                    int j = ny * map.W + nx;
                    if (seen[j] || map.Terr[j] != t0 || map.Src[j] != s0 || map.Ov[j] != o0) continue;
                    seen[j] = true; st.Push(j);
                }
            }
            foreach (int i in cells) Apply(i % map.W, i / map.W);
        }

        void Pick(Point p)
        {
            if (!map.In(p.X, p.Y)) return;
            int i = p.Y * map.W + p.X;
            int set = map.Ov[i] >= 0 ? MapData.IdSet(map.Ov[i]) : map.Src[i];
            string full = set < map.Sets.Count ? FindFull(map.Sets[set]) : null;
            if (full != null) SelectTileset(full); // passe sur la planche de la case
            if (map.Ov[i] >= 0)
            {
                selTile = MapData.IdC(map.Ov[i]) * 1000 + MapData.IdR(map.Ov[i]);
                brushBtns[3].Checked = true;
            }
            else brushBtns[map.Terr[i]].Checked = true;
            palette.Invalidate();
        }

        void CanvasDown(object sender, MouseEventArgs e)
        {
            if (map == null || ts == null) return;
            Point p = CellAt(e.X, e.Y);
            if (e.Button == MouseButtons.Right) { Pick(p); return; }
            if (e.Button != MouseButtons.Left) return;
            PushUndo();
            if (tool == 2) { Fill(p); Rebuild(); return; }
            dragging = true; dragStart = p;
            if (tool == 0) { Stamp(p); Rebuild(); }
        }

        void CanvasMove(object sender, MouseEventArgs e)
        {
            if (map == null || ts == null) return;
            Point p = CellAt(e.X, e.Y);
            if (p != hover)
            {
                hover = map.In(p.X, p.Y) ? p : new Point(-1, -1);
                if (dragging && tool == 0) { Stamp(p); Rebuild(); }
                else canvas.Invalidate();
                if (map.In(p.X, p.Y))
                {
                    int i = p.Y * map.W + p.X;
                    int id = map.Resolve(MapSet, p.X, p.Y);
                    string[] tn = { "Mur", "Sol", "Eau" };
                    int set = id >= 0 ? MapData.IdSet(id) : map.Src[i];
                    string setName = set < map.Sets.Count ? System.IO.Path.GetFileNameWithoutExtension(map.Sets[set]) : "?";
                    int k = setName.LastIndexOf(" - ");
                    if (k >= 0) setName = setName.Substring(k + 3);
                    status.Text = "Case (" + p.X + ", " + p.Y + ")  " + tn[map.Terr[i]] + "  planche " + setName +
                        (id >= 0 ? "  tuile [" + MapData.IdC(id) + ", " + MapData.IdR(id) + "]" : "  (planche introuvable)") +
                        (map.Ov[i] >= 0 ? " (forcee)" : "");
                }
            }
        }

        void CanvasUp(object sender, MouseEventArgs e)
        {
            if (!dragging) return;
            dragging = false;
            if (tool == 1)
            {
                Rectangle r = CellsRect(dragStart, CellAt(e.X, e.Y));
                for (int y = r.Top; y < r.Bottom; y++)
                    for (int x = r.Left; x < r.Right; x++) Apply(x, y);
                Rebuild();
            }
        }

        void OnKey(object sender, KeyEventArgs e)
        {
            if (e.Control && e.KeyCode == Keys.Z) { Undo(); e.Handled = true; }
            else if (e.Control && e.KeyCode == Keys.Y) { Redo(); e.Handled = true; }
            else if (e.Control && e.KeyCode == Keys.S) { SaveMap(false); e.Handled = true; }
            else if (!e.Control && e.KeyCode >= Keys.D1 && e.KeyCode <= Keys.D5 && !(ActiveControl is NumericUpDown))
            {
                brushBtns[e.KeyCode - Keys.D1].Checked = true; e.Handled = true;
            }
        }

        // ---------------- fichiers ----------------
        void SaveMap(bool saveAs)
        {
            if (mapFile == null || saveAs)
            {
                SaveFileDialog d = new SaveFileDialog(); d.Filter = "Carte MapMaker|*.pmdmap";
                d.InitialDirectory = baseDir;
                if (d.ShowDialog(this) != DialogResult.OK) return;
                mapFile = d.FileName;
            }
            map.Save(mapFile);
            UpdateTitle();
            status.Text = "Enregistre : " + mapFile;
        }

        void OpenMap()
        {
            OpenFileDialog d = new OpenFileDialog(); d.Filter = "Carte MapMaker|*.pmdmap";
            d.InitialDirectory = baseDir;
            if (d.ShowDialog(this) != DialogResult.OK) return;
            try
            {
                MapData m = MapData.Load(d.FileName);
                string missing = FixSets(m);
                map = m; mapFile = d.FileName;
                undo.Clear(); redo.Clear();
                string first = m.Sets.Count > 0 ? FindFull(m.Sets[0]) : null;
                if (first != null) SelectTileset(first);
                if (ts != null && m.Sets.Count == 0) m.SetIndex(RelPath(ts.Path));
                Rebuild();
                if (missing.Length > 0)
                    MessageBox.Show(this, "Planches introuvables (cases laissees en noir) :" + missing +
                        "\r\n\r\nMets les PNG dans tools\\MapMaker\\maps.");
            }
            catch (Exception ex)
            {
                MessageBox.Show(this, "Erreur d'ouverture :\r\n" + ex.Message);
            }
        }

        void ExportPng()
        {
            SaveFileDialog d = new SaveFileDialog(); d.Filter = "Image PNG|*.png";
            d.InitialDirectory = baseDir;
            if (mapFile != null) d.FileName = System.IO.Path.GetFileNameWithoutExtension(mapFile) + ".png";
            if (d.ShowDialog(this) != DialogResult.OK) return;
            mapBmp.Save(d.FileName, ImageFormat.Png);
            status.Text = "Exporte : " + d.FileName;
        }

        [STAThread]
        static void Main(string[] args)
        {
            // Mode ligne de commande : MapMaker.exe carte.pmdmap sortie.png
            if (args.Length == 2)
            {
                MapData m = MapData.Load(args[0]);
                MainForm f = new MainForm();
                f.FixSets(m);
                f.map = m;
                if (m.Sets.Count > 0 && f.FindFull(m.Sets[0]) != null) f.LoadTileset(f.FindFull(m.Sets[0]));
                f.Rebuild();
                f.mapBmp.Save(args[1], ImageFormat.Png);
                return;
            }
            Application.EnableVisualStyles();
            Application.Run(new MainForm());
        }
    }
}
