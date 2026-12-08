using System;
using System.IO;
using StartupReview;
class Fixtures {
    static void Check(bool ok){if(!ok)throw new Exception("断言失败");}
    static void Reject(Action action){try{action();}catch(IOException){return;}throw new Exception("应当拒绝");}
    static void Main(){
        string temp=Path.Combine(Path.GetTempPath(),"StartupReviewTests-"+Guid.NewGuid().ToString("N"));
        string root=Path.Combine(temp,"Startup");Directory.CreateDirectory(root);
        try{
            var store=new LinkStore(root);
            string path=Path.Combine(root,"sample.lnk");File.WriteAllText(path,"fixture");
            var r=new Entry("个人启动文件夹","sample.lnk","已配置","测试",path){Personal=true};
            string digest=store.Fingerprint(path),target=store.Destination(r,digest);
            Check(File.Exists(path) && !File.Exists(target)); // preview has no side effects
            File.AppendAllText(path,"changed");Reject(delegate{store.Move(r,digest);});
            File.WriteAllText(path,"fixture");store.Move(r,digest);
            Check(!File.Exists(path) && File.ReadAllText(target)=="fixture");
            r.Location=target;r.Saved=true;File.WriteAllText(path,"existing");
            Reject(delegate{store.Move(r,digest);});Check(File.ReadAllText(path)=="existing" && File.Exists(target));
            File.Delete(path);File.WriteAllText(target,"modified");
            Reject(delegate{store.Destination(r,store.Fingerprint(target));});
            File.WriteAllText(target,"fixture");store.Move(r,digest);
            Check(File.ReadAllText(path)=="fixture" && !File.Exists(target));
            r.Personal=false;Reject(delegate{store.Move(r,digest);});
            r.Personal=true;r.Name="../sample.lnk";Reject(delegate{store.Destination(r,digest);});
            Check(Inventory.CsvField("=test")=="\"'=test\"" && Inventory.CsvField("a,\"b")=="\"a,\"\"b\"");
            using(var w=new StringWriter()){Inventory.Export(w,new[]{r});Check(w.ToString().Contains("配置状态"));}
        }finally{Directory.Delete(temp,true);}
        Console.WriteLine("PASS: preview, changed input, backup, changed backup, collision, restore, scope, CSV.");
    }
}