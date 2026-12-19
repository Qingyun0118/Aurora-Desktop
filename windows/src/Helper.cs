// Transient worker. Uses Windows' inbox .NET Framework and WinRT projection.
// No resident runtime, no location service, no commands read from configuration.
using System;
using System.IO;
using System.Net;
using System.Text;
using System.Drawing;
using System.Drawing.Imaging;
using System.Drawing.Drawing2D;
using System.Globalization;
using System.Collections.Generic;
using System.Web.Script.Serialization;
using System.Runtime.InteropServices;
using Microsoft.Win32;
using Windows.Storage;
using Windows.System.UserProfile;
using Row=System.Collections.Generic.Dictionary<string,object>;

internal static class Helper {
    static string root=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"AuroraDesktop");
    static string Weather {get{return Path.Combine(root,"weather.ini");}}
    static string LockInfo {get{return Path.Combine(root,"lock.ini");}}
    [DllImport("kernel32",CharSet=CharSet.Unicode)]
    static extern uint GetPrivateProfileString(string section,string key,string fallback,StringBuilder value,uint size,string file);
    [DllImport("kernel32",CharSet=CharSet.Unicode)]
    static extern bool WritePrivateProfileString(string section,string key,string value,string file);
    static string Read(string file,string key) {
        var buf=new StringBuilder(4096);
        GetPrivateProfileString("Aurora",key,"",buf,4096,file);
        return buf.ToString();
    }
    static void Save(string file,string key,string value) {
        if(!File.Exists(file))File.WriteAllText(file,"[Aurora]\r\n",Encoding.Unicode);
        if(!WritePrivateProfileString("Aurora",key,value.Replace("\r"," ").Replace("\n"," "),file))
            throw new IOException("Cannot write "+file);
    }
    static Row Request(string url){
        var req=(HttpWebRequest)WebRequest.Create(url);
        req.Timeout=10000;req.ReadWriteTimeout=10000;req.UserAgent="AuroraDesktop/1.0";
        req.AutomaticDecompression=DecompressionMethods.GZip;
        using(var res=req.GetResponse())
        using(var data=new StreamReader(res.GetResponseStream(),Encoding.UTF8)){
            return new JavaScriptSerializer{MaxJsonLength=524288}.Deserialize<Row>(data.ReadToEnd());
        }
    }
    static string Coord(object value,double limit){
        double d=Convert.ToDouble(value,CultureInfo.InvariantCulture);
        if(!(Math.Abs(d)<=limit))throw new InvalidDataException();
        return d.ToString("0.#####",CultureInfo.InvariantCulture);
    }
    static string Temp(object t){
        if(t==null)throw new InvalidDataException();
        return Convert.ToInt32(t,CultureInfo.InvariantCulture).ToString();
    }
    static string Description(int code){
        if(code==0)return "晴";
        if(code<3)return "多云";
        if(code==3)return "阴";
        if(code==45||code==48)return "雾";
        if((code>=71&&code<=77)||code==85||code==86)return "雪";
        if(code>=95)return "雷雨";
        return "雨";
    }
    static void Forecast(string city,string lat,string lon){
        var obj=Request("https://api.open-meteo.com/v1/forecast?latitude="+lat+"&longitude="+lon+
            "&current=temperature_2m,apparent_temperature,weather_code,is_day&daily=temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=1");
        var current=(Row)obj["current"];var daily=(Row)obj["daily"];
        string detail=Description(Convert.ToInt32(current["weather_code"]))+"  "+Temp(current["temperature_2m"])+"°";
        string range="体感 "+Temp(current["apparent_temperature"])+"°    "+Temp(((System.Collections.IList)daily["temperature_2m_min"])[0])+
            "° / "+Temp(((System.Collections.IList)daily["temperature_2m_max"])[0])+"°";
        Save(Weather,"lat",lat);Save(Weather,"lon",lon);Save(Weather,"city",city);
        Save(Weather,"brief",detail);Save(Weather,"range",range);Save(Weather,"time",DateTime.Now.ToString("MM-dd HH:mm"));
        Save(Weather,"updated",DateTimeOffset.UtcNow.ToUnixTimeSeconds().ToString());
        Save(Weather,"offline","0");
    }
    static void WeatherJob(string query){
        string city=Read(Weather,"city"),lat=Read(Weather,"lat"),lon=Read(Weather,"lon");
        if(query.Length>0){
            var result=Request("https://geocoding-api.open-meteo.com/v1/search?count=1&language=zh&name="+Uri.EscapeDataString(query));
            if(!result.ContainsKey("results"))throw new ArgumentException("未找到城市，请尝试更完整的城市名。");
            var item=(Row)((System.Collections.IList)result["results"])[0];
            city=Convert.ToString(item["name"]);
            if(item.ContainsKey("admin1")&&city!=Convert.ToString(item["admin1"]))city+=" · "+item["admin1"];
            lat=Coord(item["latitude"],90);lon=Coord(item["longitude"],180);
        }
        if(city!="")Forecast(city,Coord(lat,90),Coord(lon,180));
    }
    static string Blur(string source,string target){
        if(File.Exists(target)&&File.GetLastWriteTimeUtc(target)>=File.GetLastWriteTimeUtc(source)
           &&File.Exists(target+".txt")&&File.ReadAllText(target+".txt")==source)return target;
        using(var img=Image.FromFile(source))
        using(var small=new Bitmap(36,Math.Max(1,Math.Min(96,img.Height*36/img.Width))))
        using(var output=new Bitmap(1920,small.Height*1920/36)){
            using(var g=Graphics.FromImage(small)){
                g.InterpolationMode=InterpolationMode.HighQualityBicubic;
                g.DrawImage(img,0,0,small.Width,small.Height);
            }
            using(var g=Graphics.FromImage(output))
            using(var shade=new SolidBrush(Color.FromArgb(76,0,0,0)))
            using(var attr=new ImageAttributes()){
                attr.SetWrapMode(WrapMode.TileFlipXY);
                g.InterpolationMode=InterpolationMode.HighQualityBilinear;
                g.DrawImage(small,new Rectangle(0,0,output.Width,output.Height),0,0,small.Width,small.Height,GraphicsUnit.Pixel,attr);
                g.FillRectangle(shade,0,0,output.Width,output.Height);
            }
            output.Save(target,ImageFormat.Jpeg);
            File.WriteAllText(target+".txt",source);
        }
        return target;
    }
    static bool DynamicLock(){
        return Convert.ToInt32(Registry.GetValue(@"HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\ContentDeliveryManager","RotatingLockScreenEnabled",0))!=0||
            Convert.ToInt32(Registry.GetValue(@"HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Lock Screen","SlideshowEnabled",0))!=0;
    }
    static string Original(){
        Uri uri=LockScreen.OriginalImageFile;
        if(uri==null||!uri.IsFile||!File.Exists(uri.LocalPath))return "";
        return uri.LocalPath;
    }
    static T Wait<T>(Windows.Foundation.IAsyncOperation<T> op){
        for(int i=0;i<300&&op.Status==Windows.Foundation.AsyncStatus.Started;i++)System.Threading.Thread.Sleep(25);
        return op.GetResults();
    }
    static void SetLock(string picture){
        var f=Wait(StorageFile.GetFileFromPathAsync(picture));
        if(Wait(UserProfilePersonalizationSettings.Current.TrySetLockScreenImageAsync(f)))return;
        var op=LockScreen.SetImageFileAsync(f);
        for(int i=0;i<400&&op.Status==Windows.Foundation.AsyncStatus.Started;i++)System.Threading.Thread.Sleep(25);
        op.GetResults();
    }
    static string Fingerprint(string path){
        using(var s=File.OpenRead(path))
        using(var h=System.Security.Cryptography.SHA256.Create())return Convert.ToBase64String(h.ComputeHash(s));
    }
    static bool VerifyLock(string expected){
        for(int i=0;i<16;i++){
            try{
                var file=Original();
                if(file!=""&&Fingerprint(file)==expected)return true;
            }catch(IOException){}
            System.Threading.Thread.Sleep(150);
        }
        return false;
    }
    static void PreparePair(string action){
        bool light=action=="light";
        var other=Read(Path.Combine(root,"settings.ini"),light?"darkWall":"lightWall");
        if(File.Exists(other))Blur(other,Path.Combine(root,light?"dark.jpg":"light.jpg"));
    }
    static void LockJob(string action,string wall){
        bool restore=action=="restore";
        string previous=Path.Combine(root,"lock-original.img");
        if(restore&&!File.Exists(LockInfo))return;
        string picture=restore?"":Blur(wall,Path.Combine(root,action+".jpg"));
        if(!UserProfilePersonalizationSettings.IsSupported()||DynamicLock())
            throw new InvalidOperationException("已保留系统锁屏。请先在 Windows 中选择可还原的静态图片。");
        var original=Original();
        if(original=="")throw new IOException("无法读取原始锁屏图。已保留系统设置。");
        string last=Read(LockInfo,"last");
        if(last!=""&&last!=Fingerprint(original)){
            if(restore){File.Delete(LockInfo);return;}
            throw new IOException("检测到外部锁屏设置变更，保留新设置。");
        }
        if(restore){
            if(last==""){File.Delete(LockInfo);return;}
            string ext=Read(LockInfo,"ext");
            var temp=Path.Combine(root,ext==".png"?"restored.png":ext==".bmp"?"restored.bmp":"restored.jpg");
            File.Copy(previous,temp,true);
            SetLock(temp);
            if(!VerifyLock(Fingerprint(previous)))throw new IOException("无法确认锁屏已还原，保留原图和备份。");
            File.Delete(LockInfo);
            return;
        }
        if(last==""){
            File.Copy(original,previous,true);
            if(Fingerprint(previous)!=Fingerprint(original))throw new IOException("无法备份原始锁屏图。");
            using(var img=Image.FromFile(previous)){
                Save(LockInfo,"ext",img.RawFormat.Equals(ImageFormat.Png)?".png":img.RawFormat.Equals(ImageFormat.Bmp)?".bmp":".jpg");
            }
        }
        if(last==Fingerprint(picture))return;
        string next=Fingerprint(picture);
        Save(LockInfo,"last",next);
        try { SetLock(picture); }
        catch { Save(LockInfo,"last",last); throw; }
        if(!VerifyLock(next)){
            var applied=Original();
            if(applied==""||Fingerprint(applied)==Fingerprint(previous))
                throw new IOException("无法确认 Windows 已应用锁屏背景。");
            Save(LockInfo,"last",Fingerprint(applied));
        }
    }
    static void ProbeLock(){
        if(File.Exists(LockInfo)||DynamicLock()||Original()==""||!UserProfilePersonalizationSettings.IsSupported())
            throw new InvalidOperationException("No reversible lock screen baseline");
        string initial=Fingerprint(Original());
        var folder=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"media","wallpapers");
        string result=Path.Combine(root,"lock-probe.txt");
        File.WriteAllText(result,"Static baseline readable\r\n");
        try{
            foreach(var mode in new[]{"light","dark"}){
                LockJob(mode,Path.Combine(folder,mode=="light"?"chihiro043.jpg":"majo011.jpg"));
                if(!VerifyLock(Fingerprint(Path.Combine(root,mode+".jpg"))))
                    throw new IOException("Unexpected lock screen format");
                File.AppendAllText(result,mode+" verified\r\n");
            }
        }finally{
            LockJob("restore","");
            if(!VerifyLock(initial))throw new IOException("Original lock image not verified");
            File.AppendAllText(result,"Original verified\r\n");
        }
    }
    [MTAThread] static int Main(string[] args){
        ServicePointManager.SecurityProtocol=SecurityProtocolType.Tls12;
        CultureInfo.CurrentCulture=CultureInfo.InvariantCulture;
        string job=args.Length==0?"":args[0];
        try{
            if(job=="test-weather"){
                root=Path.Combine(AppDomain.CurrentDomain.BaseDirectory,"checks");
                job="weather";
            }
            if(job=="test"){
                string available;
                try{available=UserProfilePersonalizationSettings.IsSupported()+", dynamic="+DynamicLock()+", readable="+(Original()!="");}
                catch(Exception ex){available="not accessible: "+ex.GetType().Name;}
                File.WriteAllText(args[2]+".probe",available);
                Blur(args[1],args[2]);return 0;
            }
            Directory.CreateDirectory(root);
            if(job=="weather")WeatherJob(args.Length>1?args[1]:"");
            else if(job=="probe-lock")ProbeLock();
            else if(job=="light"||job=="dark"||job=="restore"){
                if(job!="restore"){
                    try{PreparePair(job);}catch(Exception){ /* the active wallpaper can still be used */ }
                }
                LockJob(job,args.Length>1?args[1]:"");
            }
            else return 2;
            return 0;
        }catch(Exception ex){
            if(job!="test"){
                try{
                    if(job=="weather")Save(Weather,"offline","1");
                    Save(Path.Combine(root,"status.ini"),job=="weather"?"weather":"lock",ex.Message+" ("+ex.HResult.ToString("X")+")");
                }catch(Exception){}
            }
            return 1;
        }
    }
}
