# Draws the launcher's art (dungeon wall, torches, stone and metal frames) into assets/ui. Everything is computed here:
# nothing comes from the game. Usage: powershell -ExecutionPolicy Bypass -File tools\make_launcher_art.ps1
$out = Join-Path $PSScriptRoot "..\assets\ui"
New-Item -ItemType Directory -Force $out | Out-Null
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System; using System.Drawing; using System.Drawing.Imaging; using System.Runtime.InteropServices;
public class Img {
    public int W, H; public double[] R, G, B, A;
    public Img(int w, int h) { W = w; H = h; R = new double[w*h]; G = new double[w*h]; B = new double[w*h]; A = new double[w*h]; }
    public void Set(int x, int y, double r, double g, double b, double a) { int i = y*W+x; R[i]=r; G[i]=g; B[i]=b; A[i]=a; }
    public void Save(string path) {
        Bitmap bmp = new Bitmap(W, H, PixelFormat.Format32bppArgb);
        BitmapData d = bmp.LockBits(new Rectangle(0,0,W,H), ImageLockMode.WriteOnly, PixelFormat.Format32bppArgb);
        byte[] p = new byte[d.Stride*H];
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            int i = y*W+x, o = y*d.Stride+x*4;
            double n = N.Hash(x, y, 99) - 0.5;   // dither: no banding in the dark gradients
            p[o] = Q(B[i], n); p[o+1] = Q(G[i], n); p[o+2] = Q(R[i], n); p[o+3] = A[i] <= 0 ? (byte)0 : A[i] >= 255 ? (byte)255 : Q(A[i], n);
        }
        Marshal.Copy(p, 0, d.Scan0, p.Length); bmp.UnlockBits(d); bmp.Save(path, ImageFormat.Png); bmp.Dispose();
    }
    static byte Q(double v, double n) { return (byte)Math.Max(0, Math.Min(255, Math.Round(v + n))); }
}
public static class N {
    public static double Hash(int x, int y, int s) { unchecked { uint h = (uint)(x*374761393 + y*668265263 + s*1274126177); h = (h ^ (h >> 13)) * 1274126177u; h ^= h >> 16; return h / 4294967295.0; } }
    static double S(double t) { return t*t*(3-2*t); }
    public static double Noise(double x, double y, int s) {
        int xi = (int)Math.Floor(x), yi = (int)Math.Floor(y); double u = S(x-xi), v = S(y-yi);
        double a = Hash(xi,yi,s), b = Hash(xi+1,yi,s), c = Hash(xi,yi+1,s), d = Hash(xi+1,yi+1,s);
        return (a+(b-a)*u)*(1-v) + (c+(d-c)*u)*v;
    }
    public static double Fbm(double x, double y, int s, int oct) {
        double t = 0, amp = 0.5, n = 0; for (int i = 0; i < oct; i++) { t += amp*Noise(x,y,s+i*17); n += amp; amp *= 0.5; x *= 2.03; y *= 2.03; } return t/n;
    }
    public static double Clamp(double v, double a, double b) { return v < a ? a : v > b ? b : v; }
    public static double Step(double a, double b, double v) { double t = Clamp((v-a)/(b-a),0,1); return t*t*(3-2*t); }
    public static double Mix(double a, double b, double t) { return a+(b-a)*t; }
}
public static class Art {
    // Height of the wall: rounded blocks in staggered rows, with worn edges; -1 in the mortar.
    static double Wall(double x, double y, out double tone) {
        double wx = x + (N.Fbm(x/46, y/46, 3, 3)-0.5)*9, wy = y + (N.Fbm(x/46, y/46, 8, 3)-0.5)*9;
        double rowH = 122; int row = (int)Math.Floor(wy/rowH); double fy = wy - row*rowH;
        double cx = -260*N.Hash(row, 1, 5); int k = 0; double bw = 0;
        while (true) { bw = 170 + 150*N.Hash(row, k, 6); if (wx < cx+bw || k > 40) break; cx += bw; k++; }
        double fx = wx - cx;
        double e = Math.Min(Math.Min(fx, bw-fx), Math.Min(fy, rowH-fy));
        tone = N.Hash(row, k, 7);
        double h = N.Step(3, 17, e);
        double chip = N.Fbm(x/30, y/30, 21, 4); h -= 0.55*N.Step(0.60, 0.74, chip)*(1-N.Step(20, 46, e));
        double crack = Math.Abs(N.Fbm(x/150+tone*9, y/150, 31, 4)-0.5); if (tone > 0.5) h -= 0.4*(1-N.Step(0, 0.010, crack));
        return h + 0.30*(N.Fbm(x/17, y/17, 41, 5)-0.5) + 0.35*(N.Fbm(x/90, y/90, 51, 3)-0.5);
    }
    public static void Background(string path, int W, int H) {
        Img im = new Img(W, H); double t0, t1, t2;
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            double h = Wall(x, y, out t0), hx = Wall(x+1.5, y, out t1), hy = Wall(x, y+1.5, out t2);
            double light = 0.62 + 1.15*(h-hy)*-1*-1*-1 + 0.75*(h-hx);   // lit from above, slightly from the left
            light = N.Clamp(light, 0.12, 1.5);
            double stone = (0.74 + 0.42*t0) * (0.8 + 0.4*N.Fbm(x/9.0, y/9.0, 61, 4)) * N.Mix(0.30, 1, N.Clamp(h, 0, 1));
            double dx = (x-W/2.0)/(W/2.0), dy = (y-H*0.36)/(H*0.72), vig = 1 - 0.62*N.Step(0.35, 1.25, Math.Sqrt(dx*dx*0.8+dy*dy));
            double v = 84*light*stone*vig, moss = N.Step(0.60, 0.78, N.Fbm(x/120.0, y/120.0, 71, 4))*0.16;
            im.Set(x, y, v*(1.06-moss), v*0.95, v*(0.84-moss*0.5), 255);
        }
        im.Save(path);
    }
    // Smooth dark slab behind text.
    public static void Slab(string path, int W, int H) {
        Img im = new Img(W, H);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            double v = 25 + 9*(N.Fbm(x/180.0, y/180.0, 5, 4)-0.5) + 10*(N.Fbm(x/5.0, y/5.0, 9, 3)-0.5) + 5*(1-(double)y/H);
            im.Set(x, y, v*1.10, v*0.96, v*0.82, 246);
        }
        im.Save(path);
    }
    static double Box(double x, double y, double w, double h, double r) {   // signed distance, negative inside
        double qx = Math.Abs(x-w/2)-(w/2-r), qy = Math.Abs(y-h/2)-(h/2-r);
        return Math.Sqrt(Math.Max(qx,0)*Math.Max(qx,0)+Math.Max(qy,0)*Math.Max(qy,0)) + Math.Min(Math.Max(qx,qy),0) - r;
    }
    // Metal frame with riveted corner plates; the middle is empty. Used as a nine-patch (corners: 56px).
    static double FrameH(double x, double y, int S) {
        double d = -Box(x, y, S, S, 10); double band = 13;
        double h = d < 0 ? -1 : d < band ? Math.Sqrt(Math.Max(0, 1-Math.Pow((d-band/2)/(band/2), 2)))*0.8 : -1;
        double cx = Math.Min(x, S-x), cy = Math.Min(y, S-y);
        double plate = Math.Min(Math.Min(cx, cy)-1.5, 52-(cx+cy));   // cut corner
        if (plate > 0 && d > 0) h = Math.Max(h, 0.95*N.Step(0, 4, plate));
        double rv = Math.Sqrt((cx-18)*(cx-18)+(cy-18)*(cy-18)); if (rv < 6.5) h = 1.0 + 0.8*Math.Sqrt(1-(rv/6.5)*(rv/6.5));
        return h;
    }
    public static void Frame(string path, int S, double r, double g, double b) {
        Img im = new Img(S, S);
        for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
            double px = x+0.5, py = y+0.5, h = FrameH(px, py, S);
            if (h < 0) {
                double d = -Box(px, py, S, S, 10);   // shadow the frame casts on the slab
                im.Set(x, y, 0, 0, 0, d > 0 ? 150*(1-N.Step(12, 30, d)) : 0); continue;
            }
            double l = 0.62 + 1.5*(h-FrameH(px, py-1, S)) + 0.7*(h-FrameH(px-1, py, S));
            l = N.Clamp(l, 0.18, 1.7)*(0.86+0.28*N.Fbm(x/6.0, y/6.0, 13, 3));
            im.Set(x, y, r*l, g*l, b*l, 255);
        }
        im.Save(path);
    }
    // Bevelled plate for buttons. Nine-patch, corners 20px.
    public static void Plate(string path, int W, int H, double[] top, double[] bot, double[] rim, double glow) {
        Img im = new Img(W, H);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            double d = -Box(x+0.5, y+0.5, W, H, 6), t = (double)y/(H-1), a = 255*N.Clamp(d+0.5, 0, 1);
            double r = N.Mix(top[0],bot[0],t), g = N.Mix(top[1],bot[1],t), b = N.Mix(top[2],bot[2],t);
            if (d < 3) { double l = N.Mix(1.18, 0.72, N.Step(0.15, 0.85, t)); r = rim[0]*l; g = rim[1]*l; b = rim[2]*l; }
            else if (d < 5) { double k = 0.42; r *= k; g *= k; b *= k; }
            else if (d < 7) { double k = N.Mix(1.38, 0.80, N.Step(0.15, 0.85, t)); r *= k; g *= k; b *= k; }
            else if (glow > 0) { double k = glow*(1-N.Step(7, 22, d)); r += 120*k; g += 80*k; b += 22*k; }
            im.Set(x, y, Math.Min(r,255), Math.Min(g,255), Math.Min(b,255), a);
        }
        im.Save(path);
    }
    public static void Gem(string path, double r, double g, double b) {
        int S = 48; Img im = new Img(S, S);
        for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
            double dx = x+0.5-S/2.0, dy = y+0.5-S/2.0, m = Math.Abs(dx)+Math.Abs(dy), R0 = S/2.0-1, a = 255*N.Clamp(R0-m+0.5, 0, 1), l;
            if (m > R0-5) { double k = dy < 0 ? 1.15 : 0.6; im.Set(x, y, 176*k, 140*k, 76*k, a); continue; }
            if (m > R0-7) { im.Set(x, y, 14, 10, 6, a); continue; }
            l = m < 8 ? 1.12 : dy < 0 ? (dx < 0 ? 1.35 : 0.95) : (dx < 0 ? 0.72 : 0.50);
            double s = Math.Exp(-((dx+5)*(dx+5)+(dy+7)*(dy+7))/9)*120;
            im.Set(x, y, Math.Min(255,r*l+s), Math.Min(255,g*l+s), Math.Min(255,b*l+s), a);
        }
        im.Save(path);
    }
    // Flame frames in one strip; the noise scrolls through a loop, so the last frame leads into the first.
    public static void Flame(string path, int frames, int W, int H) {
        Img im = new Img(W*frames, H);
        for (int f = 0; f < frames; f++) for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            double u = (x+0.5)/W*2-1, v = 1-(y+0.5)/H, p = (double)f/frames, per = 3;   // v: 0 at the base, 1 at the tip
            double a0 = N.Fbm(u*1.7+10, v*2.6-p*per, 81, 3), a1 = N.Fbm(u*1.7+10, v*2.6-(p-1)*per, 81, 3), n = N.Mix(a0, a1, p);
            double b0 = N.Fbm(u*3.6+30, v*5.0-p*per*2, 91, 3), b1 = N.Fbm(u*3.6+30, v*5.0-(p-1)*per*2, 91, 3), n2 = N.Mix(b0, b1, p);
            double bend = (n-0.5)*1.5*v, w = 0.60*Math.Pow(N.Clamp(v/0.16,0,1),0.5)*Math.Pow(Math.Max(0,1-v),0.72)+0.02;
            double q = 1-Math.Abs(u+bend)/w; q += (n2-0.5)*1.7*(0.25+v); q -= N.Step(0.72, 1.0, v)*0.9;
            double edge = 1-N.Step(0.82, 1.0, Math.Abs(u)); double i = N.Clamp(q, 0, 1)*edge*N.Step(0, 0.05, v);
            double heat = N.Clamp(i*1.5*(1.12-v*0.75), 0, 1);
            double r = 255, g = N.Mix(62, 238, Math.Pow(heat,0.9)), b = N.Mix(8, 160, Math.Pow(heat, 2.6));
            im.Set(f*W+x, y, r, g, b, 250*N.Step(0.0, 0.42, i));
        }
        im.Save(path);
    }
    public static void Glow(string path, int S) {
        Img im = new Img(S, S);
        for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
            double dx = (x+0.5)/S*2-1, dy = (y+0.5)/S*2-1, d = Math.Sqrt(dx*dx+dy*dy), k = Math.Max(0, 1-d);
            im.Set(x, y, 255, 138, 46, 150*k*k*(0.6+0.4*k));
        }
        im.Save(path);
    }
    // Wall torch: iron cup, wooden shaft, two bands and a wall plate.
    public static void Sconce(string path, int W, int H) {
        Img im = new Img(W, H); double c = W/2.0;
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            double dx = x+0.5-c, t = (double)y/H, hw = 0; double[] col = null;
            if (t > 0.42 && t < 0.80 && Math.Abs(dx) < 27) { double e = 27-Math.Abs(dx); double l = e < 3 ? 0.6 : 0.85; col = new double[]{50*l,47*l,46*l}; double rv = Math.Min(Math.Sqrt(Math.Pow(Math.Abs(dx)-19,2)+Math.Pow(y-0.47*H,2)), Math.Sqrt(Math.Pow(Math.Abs(dx)-19,2)+Math.Pow(y-0.75*H,2))); if (rv < 4) col = new double[]{122,112,100}; }
            hw = N.Mix(13, 7, t);
            if (t >= 0.16 && Math.Abs(dx) < hw) { double s = Math.Sqrt(1-Math.Pow(dx/hw,2)), g = 0.8+0.4*N.Fbm(x/3.0, y/26.0, 15, 3); double l = (0.35+0.85*s)*g*N.Mix(1.25,0.7,t); col = new double[]{112*l,70*l,38*l}; }
            if ((t > 0.50 && t < 0.56 || t > 0.66 && t < 0.72) && Math.Abs(dx) < hw+3) { double s = Math.Sqrt(1-Math.Pow(dx/(hw+3),2)); col = new double[]{118*(0.3+s*0.8),104*(0.3+s*0.8),88*(0.3+s*0.8)}; }
            double cup = N.Mix(31, 15, N.Clamp(t/0.26,0,1));
            if (t < 0.26 && Math.Abs(dx) < cup) { double s = Math.Sqrt(1-Math.Pow(dx/cup,2)), l = 0.30+0.80*s; if (t < 0.045) l *= 1.7; else if (t > 0.10 && t < 0.13) l *= 0.5; col = new double[]{120*l,98*l,72*l}; }
            if (t > 0.97 && Math.Abs(dx) > hw-3) col = null;
            if (col != null) im.Set(x, y, Math.Min(255,col[0]), Math.Min(255,col[1]), Math.Min(255,col[2]), 255);
        }
        im.Save(path);
    }
    // Engraved line that fades out at both ends.
    public static void Rule(string path, int W, int H) {
        Img im = new Img(W, H);
        for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
            double f = N.Step(0, 0.3, 1-Math.Abs((x+0.5)/W*2-1)), l = y < H/2 ? 1.0 : 0.45; im.Set(x, y, 190*l, 150*l, 78*l, 255*f);
        }
        im.Save(path);
    }
}
"@
$o = (Resolve-Path $out).Path
[Art]::Background("$o\wall.png", 1920, 1200)
[Art]::Slab("$o\slab.png", 1024, 768)
[Art]::Frame("$o\frame.png", 160, 150, 118, 70)
[Art]::Plate("$o\btn.png", 96, 56, @(62,53,42), @(38,32,25), @(112,90,54), 0)
[Art]::Plate("$o\btn-hot.png", 96, 56, @(88,71,46), @(54,43,28), @(240,200,110), 0.35)
[Art]::Plate("$o\btn-on.png", 96, 56, @(74,56,26), @(50,37,16), @(214,166,66), 0.22)
[Art]::Plate("$o\btn-gold.png", 96, 56, @(236,192,88), @(176,124,36), @(255,226,146), 0)
[Art]::Plate("$o\btn-gold-hot.png", 96, 56, @(255,220,128), @(206,152,54), @(255,246,214), 0.3)
[Art]::Plate("$o\btn-off.png", 96, 56, @(46,41,34), @(32,28,23), @(74,62,42), 0)
[Art]::Plate("$o\btn-red.png", 96, 56, @(84,34,26), @(52,20,16), @(150,62,46), 0)
[Art]::Plate("$o\btn-red-hot.png", 96, 56, @(128,48,34), @(82,28,20), @(240,132,104), 0.2)
[Art]::Gem("$o\gem-yellow.png", 226, 182, 44); [Art]::Gem("$o\gem-blue.png", 52, 102, 214)
[Art]::Gem("$o\gem-red.png", 206, 44, 36); [Art]::Gem("$o\gem-green.png", 44, 158, 72)
[Art]::Flame("$o\flame.png", 12, 128, 192)
[Art]::Glow("$o\glow.png", 512)
[Art]::Sconce("$o\sconce.png", 72, 150)
[Art]::Rule("$o\rule.png", 512, 4)
Get-ChildItem $o | ForEach-Object { "{0,-18} {1,8:N0}" -f $_.Name, $_.Length }
