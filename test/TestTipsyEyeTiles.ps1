param(
  [string]$PackagePath = (Join-Path $PSScriptRoot '..\skins\tipsy_couple')
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Runtime.InteropServices;
public static class TipsyTileContract {
 static byte[] Read(string path,int width,int height) {
  using(var image=new Bitmap(path)) {
   if(image.Width!=width||image.Height!=height)throw new Exception("Tile size mismatch");
   var data=image.LockBits(new Rectangle(0,0,width,height),ImageLockMode.ReadOnly,PixelFormat.Format32bppArgb);
   try {
    byte[] bytes=new byte[width*height*4];
    for(int y=0;y<height;y++)Marshal.Copy(IntPtr.Add(data.Scan0,y*data.Stride),bytes,y*width*4,width*4);
    for(int i=0;i<bytes.Length;i+=4)for(int c=0;c<3;c++)bytes[i+c]=(byte)((bytes[i+c]*bytes[i+3]+127)/255);
    return bytes;
   } finally {image.UnlockBits(data);}
  }
 }
 static bool Ellipse(int x,int y,int left,int top,int width,int height) {
  double dx=(x-left-width/2.0)/(width/2.0),dy=(y-top-height/2.0)/(height/2.0);
  return dx*dx+dy*dy<1;
 }
 static bool Allowed(int x,int y) {
  if((x>=1020&&x<1190&&y>=375&&y<650)||
     (x>=1235&&x<1410&&y>=445&&y<655)||
     (x>=1290&&x<1530&&y>=348&&y<548))return false;
  return Ellipse(x,y,685,365,215,113)||
   (x<1020&&Ellipse(x,y,948,355,92,73))||
   (y<353&&Ellipse(x,y,1305,273,138,83))||
   Ellipse(x,y,1525,331,155,118);
 }
 public static string Verify(string package) {
  byte[] canonical=Read(Path.Combine(package,"characters/couple_idle.png"),2172,724);
  string[] names={"fox_open.png","fox_halfclosed.png","dog_open.png","dog_halfclosed.png"};
  int[] widths={355,355,375,375},heights={123,123,176,176},lefts={685,685,1305,1305},tops={355,355,273,273};
  byte[][] tiles=new byte[4][];long tileBytes=0;
  for(int i=0;i<4;i++){tiles[i]=Read(Path.Combine(package,"animations/eyes",names[i]),widths[i],heights[i]);tileBytes+=tiles[i].Length;}
  long cpu=2L*canonical.Length+2890236L+tileBytes;
  if(cpu>32L*1024*1024)throw new Exception("CPU budget exceeded");
  byte[] work=new byte[canonical.Length];
  for(int fox=0;fox<3;fox++)for(int dog=0;dog<3;dog++){
   Buffer.BlockCopy(canonical,0,work,0,work.Length);
   int[] states={fox,dog};
   for(int animal=0;animal<2;animal++){
    if(states[animal]==0)continue;int i=animal*2+states[animal]-1;
    for(int y=0;y<heights[i];y++)Buffer.BlockCopy(tiles[i],y*widths[i]*4,work,((tops[i]+y)*2172+lefts[i])*4,widths[i]*4);
   }
   for(int y=0;y<724;y++)for(int x=0;x<2172;x++){
    int k=(y*2172+x)*4;
    if(work[k+3]!=canonical[k+3])throw new Exception("Alpha changed");
    if(!Allowed(x,y))for(int c=0;c<4;c++)if(work[k+c]!=canonical[k+c])throw new Exception("Stationary region changed");
   }
  }
  return "PASS: all 9 independent eye combinations preserve stationary pixels and alpha; CPU bytes="+cpu;
 }
}
'@
[TipsyTileContract]::Verify([IO.Path]::GetFullPath($PackagePath))
