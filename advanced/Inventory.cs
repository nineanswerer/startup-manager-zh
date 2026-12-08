using System;
using System.IO;
using System.Text;
using System.Linq;
using System.Collections.Generic;
using System.Security.Cryptography;
using Microsoft.Win32;
using System.Management;

namespace StartupReview {
internal sealed class Entry {
    public string Category, Name, Status, Detail, Location;
    public bool Personal, Saved;
    public Entry(string category,string name,string status,string detail,string location) {
        Category=category; Name=name; Status=status; Detail=detail; Location=location;
    }
    public string[] Fields() {return new[]{Category,Name,Status,Detail,Location};}
}
internal sealed class LinkStore {
    public readonly string Root, Backup;
    public LinkStore(string root) {
        Root=Path.GetFullPath(root);
        Backup=Path.Combine(Path.GetDirectoryName(Root),"StartupManager-LinkBackup");
    }
    static void Ordinary(string path) {
        for(string p=path;p!=null;p=Path.GetDirectoryName(p)) {
            if((File.GetAttributes(p)&FileAttributes.ReparsePoint)!=0)
                throw new IOException("该位置包含重定向链接，已停止操作。");
        }
    }
    static string Digest(Stream stream) {
        using(var sha=SHA256.Create())return BitConverter.ToString(sha.ComputeHash(stream)).Replace("-","");
    }
    public string Fingerprint(string path) {
        Ordinary(path);
        using(var file=File.OpenRead(path))return Digest(file);
    }
    public string Destination(Entry item,string hash) {
        if(!item.Personal || Path.GetFileName(item.Name)!=item.Name ||
           !String.Equals(Path.GetExtension(item.Name),".lnk",StringComparison.OrdinalIgnoreCase) ||
           hash.Length!=64 || !hash.All(Uri.IsHexDigit))throw new IOException("仅支持个人启动文件夹中的快捷方式。");
        string active=Path.Combine(Root,item.Name);
        string saved=Path.Combine(Backup,hash,item.Name);
        if(!String.Equals(item.Location,item.Saved?saved:active,StringComparison.OrdinalIgnoreCase))
            throw new IOException("路径或备份内容不一致，请刷新。");
        return item.Saved?active:saved;
    }
    public void Move(Entry item,string expected) {
        string dest=Destination(item,expected);
        Ordinary(item.Location);
        using(var file=new FileStream(item.Location,FileMode.Open,FileAccess.Read,FileShare.Read|FileShare.Delete)) {
            if(Digest(file)!=expected)throw new IOException("预览后文件发生变化，请刷新。");
            string folder=Path.GetDirectoryName(dest);
            if(!item.Saved){
                Ordinary(Path.GetDirectoryName(Backup));
                Directory.CreateDirectory(Backup);Ordinary(Backup);
                Directory.CreateDirectory(folder);
            }
            Ordinary(folder);
            File.Move(item.Location,dest); // Same-volume move; refuses to overwrite an existing file.
        }
    }
}
internal sealed class Inventory {
    public readonly List<Entry> Rows=new List<Entry>();
    public readonly List<string> Incomplete=new List<string>();
    readonly LinkStore store;
    public Inventory(LinkStore storage){store=storage;}
    void Read(string label,Action action){
        try{action();}catch(Exception ex){Incomplete.Add(label+"（"+ex.GetType().Name+"）");}
    }
    void Files(string folder,string category,bool personal,bool saved){
        if(!Directory.Exists(folder))return;
        foreach(string p in Directory.GetFiles(folder)){
            string name=Path.GetFileName(p);
            if(String.Equals(name,"desktop.ini",StringComparison.OrdinalIgnoreCase))continue;
            Rows.Add(new Entry(category,name,saved?"已备份停用":"已配置","登录时处理启动文件夹中的项目",p){
                Personal=personal && String.Equals(Path.GetExtension(name),".lnk",StringComparison.OrdinalIgnoreCase),Saved=saved});
        }
    }
    void Login(RegistryHive hive,RegistryView view,string sub) {
        using(var baseKey=RegistryKey.OpenBaseKey(hive,view))
        using(var key=baseKey.OpenSubKey(@"Software\Microsoft\Windows\CurrentVersion\"+sub,false)){
            if(key==null)return;
            foreach(string name in key.GetValueNames()){
                var value=key.GetValue(name,null,RegistryValueOptions.DoNotExpandEnvironmentNames) as string;
                if(!String.IsNullOrWhiteSpace(value))Rows.Add(new Entry("登录注册表",name,"已配置",value,key.Name+" · "+view));
            }
        }
    }
    void SystemEntries(string cls,string category){
        var options=new EnumerationOptions{ReturnImmediately=true,Timeout=TimeSpan.FromSeconds(20)};
        using(var q=new ManagementObjectSearcher(@"root\cimv2","SELECT Name,DisplayName,StartMode,PathName FROM "+cls,options))
        using(var results=q.Get()){
            foreach(ManagementObject v in results)using(v){
                string mode=Convert.ToString(v["StartMode"]);
                var modes=new Dictionary<string,string>{{"Auto","自动"},{"Manual","手动"},{"Disabled","已禁用"},{"Boot","引导"},{"System","系统"}};
                string state;if(!modes.TryGetValue(mode,out state))state=mode;
                Rows.Add(new Entry(category,Convert.ToString(v["DisplayName"]),state,Convert.ToString(v["PathName"]),Convert.ToString(v["Name"])));
            }
        }
    }
    void ScheduledTasks(){
        using(var q=new ManagementObjectSearcher(@"root\Microsoft\Windows\TaskScheduler",
                "SELECT TaskName,TaskPath,State FROM MSFT_ScheduledTask"))
        using(var results=q.Get()){
            string[] states={"未知","已禁用","已排队","就绪","正在运行"};
            foreach(ManagementObject v in results)using(v){
                int i=Convert.ToInt32(v["State"]);
                Rows.Add(new Entry("计划任务",Convert.ToString(v["TaskName"]),i>=0&&i<states.Length?states[i]:"待确认",
                    "由任务计划程序按触发条件运行",Convert.ToString(v["TaskPath"])));
            }
        }
    }
    public void Scan(){
        foreach(RegistryHive hive in new[]{RegistryHive.CurrentUser,RegistryHive.LocalMachine})
            foreach(RegistryView view in hive==RegistryHive.CurrentUser?new[]{RegistryView.Registry64}:new[]{RegistryView.Registry64,RegistryView.Registry32})
                foreach(string sub in new[]{"Run","RunOnce"})Read("登录注册表 "+hive+" "+view+" "+sub,delegate{Login(hive,view,sub);});
        Read("个人启动文件夹",delegate{Files(store.Root,"个人启动文件夹",true,false);});
        Read("公共启动文件夹",delegate{Files(Environment.GetFolderPath(Environment.SpecialFolder.CommonStartup),"公共启动文件夹",false,false);});
        Read("个人快捷方式备份",delegate{
            if(Directory.Exists(store.Backup))foreach(string p in Directory.GetDirectories(store.Backup)){
                string id=Path.GetFileName(p);
                if(id.Length==64 && id.All(Uri.IsHexDigit) && (File.GetAttributes(p)&FileAttributes.ReparsePoint)==0)
                    Read("备份记录",delegate{Files(p,"个人快捷方式备份",true,true);});
            }});
        Read("计划任务",ScheduledTasks);
        Read("服务",delegate{SystemEntries("Win32_Service","服务");});
        Read("驱动",delegate{SystemEntries("Win32_SystemDriver","驱动");});
    }
    public static string CsvField(string text){
        text=text??"";
        string trimmed=text.TrimStart();
        if(trimmed.Length>0 && "=+-@".Contains(trimmed[0]))text="'"+text;
        return "\""+text.Replace("\"","\"\"")+"\"";
    }
    public static void Export(TextWriter writer,IEnumerable<Entry> entries){
        writer.WriteLine("类别,名称,配置状态,命令或说明,位置");
        foreach(var row in entries)writer.WriteLine(String.Join(",",row.Fields().Select(CsvField)));
    }
}
}