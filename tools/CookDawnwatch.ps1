# Pack native surface inputs from the local Dawnwatch v3 texture manifest.
# Rebuilding the client only needs the two cooked maps in assets/materials.
param([string]$Source = "$PSScriptRoot/../assets/authored/environment-atlas-v3")
$ErrorActionPreference = 'Stop'
$manifest = Get-Content -Raw -Encoding UTF8 -LiteralPath (Join-Path $Source 'textures.json') | ConvertFrom-Json
$inputs = foreach($name in 'adze','sandstone','flaking','fired') {
  foreach($slot in 'color','normal','rough') {
    $m = @($manifest | Where-Object { $_.material -eq $name -and $_.slot -eq $slot })
    if($m.Count -ne 1) { throw "Missing or ambiguous $name $slot" }
    $file = Join-Path (Join-Path $Source 'textures') $m[0].file
    if((Get-FileHash -Algorithm SHA256 -LiteralPath $file).Hash -ne $m[0].sha256) { throw "Source mismatch $file" }
    $file
  }
}
Add-Type -AssemblyName System.Drawing
$drawing = @([Drawing.Bitmap].Assembly.Location,[Drawing.Rectangle].Assembly.Location)
if ($PSVersionTable.PSEdition -eq 'Core') {
  $drawing += @(Get-ChildItem -LiteralPath $PSHOME -Filter 'System.Private.Windows*.dll' | ForEach-Object FullName)
}
Add-Type -ReferencedAssemblies ($drawing | Select-Object -Unique) -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.Runtime.InteropServices;
public static class DawnwatchCooker {
    const int Size=1024, Tile=512, Border=16, Core=Tile-2*Border;
    static byte[] Read(string file) {
        using(var bmp=new Bitmap(file)) {
            if(bmp.Width!=2048 || bmp.Height!=2048) throw new Exception(file);
            var bytes=new byte[2048*2048*4];
            var data=bmp.LockBits(new Rectangle(0,0,2048,2048),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
            Marshal.Copy(data.Scan0,bytes,0,bytes.Length);
            bmp.UnlockBits(data);
            return bytes;
        }
    }
    static void Save(string path, byte[] bytes) {
        using(var bmp=new Bitmap(Size,Size,PixelFormat.Format32bppArgb)) {
            var data=bmp.LockBits(new Rectangle(0,0,Size,Size),ImageLockMode.WriteOnly,bmp.PixelFormat);
            Marshal.Copy(bytes,0,data.Scan0,bytes.Length);
            bmp.UnlockBits(data);
            bmp.Save(path,ImageFormat.Png);
        }
    }
    static byte Pack(double x) {return (byte)Math.Max(0,Math.Min(255,Math.Round(x)));}
    public static void Cook(string[] files,string output) {
        var color=new byte[Size*Size*4];
        var normal=new byte[color.Length];
        for(int tile=0;tile<4;++tile) {
            var a=Read(files[tile*3]);var n=Read(files[tile*3+1]);var r=Read(files[tile*3+2]);
            // Wrapped guards keep the first five mip levels independent.
            // Filter albedo with a gamma-2 approximation and renormalize the GL normals.
            for(int y=0;y<Tile;++y)for(int x=0;x<Tile;++x) {
                int u=(x+Core-Border)%Core,v=(y+Core-Border)%Core;
                double b=0,g=0,red=0,nx=0,ny=0,nz=0,rough=0;
                int count=0;
                for(int j=v*2048/Core;j<(v+1)*2048/Core;++j)
                for(int i=u*2048/Core;i<(u+1)*2048/Core;++i) {
                    int k=(2048*j+i)*4;
                    b+=a[k]*a[k];g+=a[k+1]*a[k+1];red+=a[k+2]*a[k+2];
                    nz+=n[k]-127.5;ny+=n[k+1]-127.5;nx+=n[k+2]-127.5;
                    rough+=r[k];++count;
                }
                int dst=((y+Tile*(tile/2))*Size+x+Tile*(tile%2))*4;
                color[dst]=Pack(Math.Sqrt(b/count));color[dst+1]=Pack(Math.Sqrt(g/count));
                color[dst+2]=Pack(Math.Sqrt(red/count));color[dst+3]=Pack(rough/count);
                double scale=127.5/Math.Max(1,Math.Sqrt(nx*nx+ny*ny+nz*nz));
                normal[dst]=Pack(127.5+nz*scale);normal[dst+1]=Pack(127.5+ny*scale);
                normal[dst+2]=Pack(127.5+nx*scale);normal[dst+3]=255;
            }
        }
        Save(output+"-color.png",color);Save(output+"-normal.png",normal);
    }
}
'@
[DawnwatchCooker]::Cook($inputs,(Join-Path $PSScriptRoot '../assets/materials/dawnwatch'))
