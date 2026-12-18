# HD texture pack for the font and the HUD, made from the player's own game.
#
#   1. Dump the textures while playing:  set GAUNTLET_DUMP_TEXTURES=C:\some\folder, then run the game
#      (RT64 writes each texture's raw TMEM there, see gauntlet_render.cpp).
#   2. powershell -File tools\make_hd_textures.ps1 -Dump C:\some\folder -Extract C:\out
#      decodes every dumped texture to <hash>.png (to look at them).
#   3. powershell -File tools\make_hd_textures.ps1 -Dump C:\some\folder -Pack build\textures
#      writes the HD versions of the textures listed in tools\hd_textures.txt as an RT64 texture pack, which the
#      game loads from the "textures" folder next to the executable.
#
# Nothing from the game is stored in the repository: the pack is rebuilt from the dump.
param([Parameter(Mandatory)][string]$Dump, [string]$Extract = "", [string]$Pack = "", [int]$Scale = 4)

Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System;
using System.IO;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
using System.Text.RegularExpressions;

public static class Tmem {
    static int Num(string json, string key) {
        Match m = Regex.Match(json, "\"" + key + "\"\\s*:\\s*(-?\\d+)");
        return m.Success ? int.Parse(m.Groups[1].Value) : 0;
    }

    // Same addressing as RT64's TextureDecoder.hlsli (sampleTMEM).
    static int Load(byte[] tmem, int rel, int mask, int or, bool oddRow, int start, int stride) {
        int final;
        if (oddRow && stride > 0) {
            int rowStart = (rel / stride) * stride;
            int word = (rel - rowStart) / 4;
            final = start + rowStart + ((word ^ 1) * 4) + (rel & 3);
        } else {
            final = start + rel;
        }
        return tmem[((final & mask) | or) & 0xFFF];
    }

    static int Expand5(int v) { return (v << 3) | (v >> 2); }

    static int Rgba16(int c) {
        int r = Expand5((c >> 11) & 31), g = Expand5((c >> 6) & 31), b = Expand5((c >> 1) & 31), a = (c & 1) * 255;
        return (a << 24) | (r << 16) | (g << 8) | b;
    }
    static int Gray(int i, int a) { return (a << 24) | (i << 16) | (i << 8) | i; }

    public static Bitmap Decode(byte[] tmem, string json) {
        int width = Num(json, "width"), height = Num(json, "height");
        int fmt = Num(json, "fmt"), siz = Num(json, "siz"), palette = Num(json, "palette");
        int address = Num(json, "tmem") << 3, stride = Num(json, "line") << 3;
        int tlut = json.Contains("\"RGBA16\"") ? 2 : (json.Contains("\"IA16\"") ? 3 : 0);
        if (width <= 0 || height <= 0 || width > 1024 || height > 1024) return null;
        bool rgba32 = fmt == 0 && siz == 3;
        int shift = rgba32 ? 2 : siz;
        int mask = (rgba32 || tlut > 0) ? 0x7FF : 0xFFF;
        int[] px = new int[width * height];
        for (int y = 0; y < height; y++) {
            bool odd = (y & 1) != 0;
            for (int x = 0; x < width; x++) {
                int pa = y * stride + ((x << shift) >> 1);
                int v0 = Load(tmem, pa, mask, 0, odd, address, stride);
                int v1 = Load(tmem, pa + 1, mask, 0, odd, address, stride);
                int v4 = (v0 >> ((x & 1) != 0 ? 0 : 4)) & 15;
                int c;
                if (tlut > 0) {
                    int pal = siz == 0 ? 0x800 + (palette << 7) + (v4 << 3) : 0x800 + (v0 << 3);
                    int pv = tmem[(pal + 1) & 0xFFF] | (tmem[pal & 0xFFF] << 8);
                    c = tlut == 2 ? Rgba16(pv) : Gray((pv >> 8) & 255, pv & 255);
                } else if (siz == 0) {
                    if (fmt == 3) { int i = v4 & 14; i = (i << 4) | (i << 1) | (i >> 2); c = Gray(i, (v4 & 1) * 255); }
                    else { int i = (v4 << 4) | v4; c = Gray(i, i); }
                } else if (siz == 1) {
                    if (fmt == 3) { int i = (v0 >> 4) & 15, a = v0 & 15; c = Gray((i << 4) | i, (a << 4) | a); }
                    else c = Gray(v0, v0);
                } else if (siz == 2) {
                    int v16 = v1 | (v0 << 8);
                    if (fmt == 0) c = Rgba16(v16);
                    else if (fmt == 3) c = Gray(v0, v1);
                    else c = Gray(v0, v1);
                } else {
                    int pa2 = rgba32 ? pa : pa + 2, or = rgba32 ? 0x800 : 0;
                    int v2 = Load(tmem, pa2, mask, or, odd, address, stride);
                    int v3 = Load(tmem, pa2 + 1, mask, or, odd, address, stride);
                    c = (v3 << 24) | (v0 << 16) | (v1 << 8) | v2;
                }
                px[y * width + x] = c;
            }
        }
        Bitmap bmp = new Bitmap(width, height, PixelFormat.Format32bppArgb);
        BitmapData d = bmp.LockBits(new Rectangle(0, 0, width, height), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
        Marshal.Copy(px, 0, d.Scan0, px.Length);
        bmp.UnlockBits(d);
        return bmp;
    }

    public static Bitmap DecodeFile(string tmemPath) {
        string baseName = tmemPath.Substring(0, tmemPath.Length - ".tmem".Length);
        string json = File.ReadAllText(baseName + ".tile.json");
        return Decode(File.ReadAllBytes(tmemPath), json);
    }
}
"@

$tmems = Get-ChildItem -Path $Dump -Filter *.tmem
if ($Extract) {
    New-Item -ItemType Directory -Force $Extract | Out-Null
    $n = 0
    foreach ($f in $tmems) {
        $bmp = [Tmem]::DecodeFile($f.FullName)
        if ($bmp) {
            $hash = $f.Name.Split('.')[0]
            $bmp.Save((Join-Path $Extract "$hash.png"))
            $bmp.Dispose(); $n++
        }
    }
    "extracted $n textures to $Extract"
}

if ($Pack) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;

public static class Upscale {
    static float Cubic(float a, float b, float c, float d, float t) {
        // Catmull-Rom
        return b + 0.5f * t * (c - a + t * (2f * a - 5f * b + 4f * c - d + t * (3f * (b - c) + d - a)));
    }
    static float At(float[] p, int w, int h, int x, int y) {
        x = Math.Max(0, Math.Min(w - 1, x)); y = Math.Max(0, Math.Min(h - 1, y));
        return p[y * w + x];
    }
    public static float[] Bicubic(float[] p, int w, int h, int s) {
        int W = w * s, H = h * s; float[] o = new float[W * H];
        for (int Y = 0; Y < H; Y++) {
            float fy = (Y + 0.5f) / s - 0.5f; int y = (int)Math.Floor(fy); float ty = fy - y;
            for (int X = 0; X < W; X++) {
                float fx = (X + 0.5f) / s - 0.5f; int x = (int)Math.Floor(fx); float tx = fx - x;
                float[] col = new float[4];
                for (int k = 0; k < 4; k++)
                    col[k] = Cubic(At(p, w, h, x - 1, y - 1 + k), At(p, w, h, x, y - 1 + k), At(p, w, h, x + 1, y - 1 + k), At(p, w, h, x + 2, y - 1 + k), tx);
                o[Y * W + X] = Math.Max(0f, Math.Min(1f, Cubic(col[0], col[1], col[2], col[3], ty)));
            }
        }
        return o;
    }
    public static float[] Blur(float[] p, int w, int h, float sigma) {
        int r = (int)Math.Ceiling(sigma * 2.5f); float[] k = new float[2 * r + 1]; float sum = 0;
        for (int i = -r; i <= r; i++) { k[i + r] = (float)Math.Exp(-i * i / (2 * sigma * sigma)); sum += k[i + r]; }
        for (int i = 0; i < k.Length; i++) k[i] /= sum;
        float[] t = new float[w * h], o = new float[w * h];
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { float v = 0; for (int i = -r; i <= r; i++) v += k[i + r] * At(p, w, h, x + i, y); t[y * w + x] = v; }
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { float v = 0; for (int i = -r; i <= r; i++) v += k[i + r] * At(t, w, h, x, y + i); o[y * w + x] = v; }
        return o;
    }
    // Smooth outline: scale the coverage, soften the pixel staircase, then sharpen the edge again around 50%.
    public static float[] Outline(float[] p, int w, int h, int s, float contrast) {
        float[] o = Blur(Bicubic(p, w, h, s), w * s, h * s, 0.35f * s);
        for (int i = 0; i < o.Length; i++) o[i] = Math.Max(0f, Math.Min(1f, (o[i] - 0.5f) * contrast + 0.5f));
        return o;
    }
    // fmt 4 (I): the texel is intensity in every channel. fmt 3 (IA): gray color plus alpha. Others: RGBA.
    public static Bitmap Scale(Bitmap src, int s, int fmt) {
        int w = src.Width, h = src.Height;
        float[] r = new float[w * h], g = new float[w * h], b = new float[w * h], a = new float[w * h];
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            Color c = src.GetPixel(x, y); int i = y * w + x;
            r[i] = c.R / 255f; g[i] = c.G / 255f; b[i] = c.B / 255f; a[i] = c.A / 255f;
        }
        float contrast = s * 0.9f;
        float[] R, G, B, A;
        if (fmt == 4) { A = Outline(a, w, h, s, contrast); R = G = B = A; }
        else { A = Outline(a, w, h, s, contrast); R = Bicubic(r, w, h, s); G = Bicubic(g, w, h, s); B = Bicubic(b, w, h, s); }
        int W = w * s, H = h * s; int[] px = new int[W * H];
        for (int i = 0; i < px.Length; i++)
            px[i] = ((int)(A[i] * 255 + 0.5f) << 24) | ((int)(R[i] * 255 + 0.5f) << 16) | ((int)(G[i] * 255 + 0.5f) << 8) | (int)(B[i] * 255 + 0.5f);
        Bitmap o = new Bitmap(W, H, PixelFormat.Format32bppArgb);
        BitmapData d = o.LockBits(new Rectangle(0, 0, W, H), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
        Marshal.Copy(px, 0, d.Scan0, px.Length); o.UnlockBits(d);
        return o;
    }
}
"@
    $listFile = Join-Path $PSScriptRoot "hd_textures.txt"
    $hashes = Get-Content $listFile | Where-Object { $_ -match '^[0-9a-f]{16}' } | ForEach-Object { $_.Substring(0, 16) }
    New-Item -ItemType Directory -Force $Pack | Out-Null
    # Read every listed texture with its RDRAM address and row, so strips of one image are joined first.
    $items = foreach ($h in $hashes) {
        $tmem = Join-Path $Dump "$h.v5.tmem"
        if (-not (Test-Path $tmem)) { Write-Warning "$h is not in the dump"; continue }
        $tile = Get-Content (Join-Path $Dump "$h.v5.tile.json") -Raw | ConvertFrom-Json
        $rice = Get-Content (Join-Path $Dump "$h.v5.rice.json") -Raw | ConvertFrom-Json
        [pscustomobject]@{ hash = $h; bmp = [Tmem]::DecodeFile($tmem); fmt = [int]$tile.tile.fmt
            key = "$($rice.texture.address)/$($tile.width)"; row = [int]($tile.tile.ult / 4) }
    }
    $entries = @()
    foreach ($group in ($items | Group-Object key)) {
        $parts = $group.Group | Sort-Object row
        $top = $parts[0].row; $w = $parts[0].bmp.Width
        $h = ($parts | ForEach-Object { $_.row - $top + $_.bmp.Height } | Measure-Object -Maximum).Maximum
        $whole = New-Object System.Drawing.Bitmap $w, $h, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
        $g = [System.Drawing.Graphics]::FromImage($whole); $g.CompositingMode = 'SourceCopy'
        foreach ($p in $parts) { $g.DrawImageUnscaled($p.bmp, 0, $p.row - $top) }
        $g.Dispose()
        $big = [Upscale]::Scale($whole, $Scale, $parts[0].fmt)
        foreach ($p in $parts) {
            $rect = New-Object System.Drawing.Rectangle 0, (($p.row - $top) * $Scale), ($w * $Scale), ($p.bmp.Height * $Scale)
            $piece = $big.Clone($rect, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
            $piece.Save((Join-Path $Pack "$($p.hash).png")); $piece.Dispose()
            $entries += [ordered]@{ path = "$($p.hash).png"; hashes = [ordered]@{ rt64 = $p.hash } }
        }
        $big.Dispose(); $whole.Dispose()
    }
    $db = [ordered]@{ configuration = [ordered]@{ configurationVersion = 3; autoPath = "rt64"; hashVersion = 5 }; textures = $entries }
    [System.IO.File]::WriteAllText((Join-Path (Resolve-Path $Pack) "rt64.json"), ($db | ConvertTo-Json -Depth 5))
    "wrote $($entries.Count) HD textures to $Pack"
}
