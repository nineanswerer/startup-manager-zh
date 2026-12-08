using System;
using System.Linq;
using System.IO;
using System.Text;
using System.Drawing;
using System.ComponentModel;
using System.Collections.Generic;
using System.Windows.Forms;

[assembly: System.Reflection.AssemblyProduct("启动项管家")]
[assembly: System.Reflection.AssemblyDescription("署名：九术一华")]
[assembly: System.Reflection.AssemblyTitle("启动项管家 · 进阶工具")]
[assembly: System.Reflection.AssemblyFileVersion("1.1.0.2")]

namespace StartupReview {
internal sealed class ReviewWindow:Form {
    readonly TextBox search=new TextBox();
    readonly ComboBox category=new ComboBox();
    readonly ListView list=new ListView();
    readonly Label status=new Label(), guide=new Label();
    readonly Button refresh=new Button(),export=new Button(),change=new Button();
    readonly LinkStore store=new LinkStore(Environment.GetFolderPath(Environment.SpecialFolder.Startup));
    List<Entry> rows=new List<Entry>(),visible=new List<Entry>();
    string issues="";
    Entry Selected {get{return list.SelectedItems.Count==1?(Entry)list.SelectedItems[0].Tag:null;}}
    public ReviewWindow(){
        using(var stream=typeof(ReviewWindow).Assembly.GetManifestResourceStream("StartupReview.Icon"))
            Icon=new Icon(stream,SystemInformation.IconSize);
        Text="启动项管家 · 进阶预览";ClientSize=new Size(1000,560);MinimumSize=new Size(760,400);
        Font=new Font("Microsoft YaHei UI",9);AutoScaleMode=AutoScaleMode.Dpi;
        var layout=new TableLayoutPanel{Dock=DockStyle.Fill,RowCount=4,ColumnCount=1,Padding=new Padding(20)};
        layout.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,100));
        foreach(int h in new[]{64,46,0,40})layout.RowStyles.Add(h==0?new RowStyle(SizeType.Percent,100):new RowStyle(SizeType.Absolute,h));
        Controls.Add(layout);
        BackColor=Color.FromArgb(246,250,248);guide.ForeColor=Color.FromArgb(19,73,72);guide.Font=new Font(Font.FontFamily,11);guide.Text="系统与详情\\n服务、驱动和任务可查看。只可停用或恢复个人启动文件夹中的 .lnk 快捷方式。";guide.Dock=DockStyle.Fill;layout.Controls.Add(guide);
        var bar=new FlowLayoutPanel{Dock=DockStyle.Fill,WrapContents=false};layout.Controls.Add(bar);
        category.DropDownStyle=ComboBoxStyle.DropDownList;category.Width=125;
        category.Items.AddRange(new object[]{"全部类别","登录注册表","个人启动文件夹","公共启动文件夹","个人快捷方式备份","计划任务","服务","驱动"});
        var args=Environment.GetCommandLineArgs();category.SelectedIndex=args.Length==2?2:0;if(args.Length==2)search.Text=args[1];bar.Controls.Add(category);
        bar.Controls.Add(new Label{Text="搜索",AutoSize=true,Margin=new Padding(5,7,2,0)});search.Width=142;bar.Controls.Add(search);
        foreach(var button in new[]{refresh,export,change}){button.AutoSize=true;bar.Controls.Add(button);}
        refresh.Text="刷新";export.Text="导出列表";change.Text="停止或恢复开机打开";
        list.Dock=DockStyle.Fill;list.View=View.Details;list.FullRowSelect=true;list.MultiSelect=false;list.HideSelection=false;
        string[] columns={"类别","名称","当前状态","命令或说明","位置"};
        int[] widths={120,200,95,340,300};
        for(int i=0;i<columns.Length;i++)list.Columns.Add(columns[i],widths[i]);
        layout.Controls.Add(list);status.Dock=DockStyle.Fill;status.AutoEllipsis=true;layout.Controls.Add(status);
        search.TextChanged+=delegate{Filter();};category.SelectedIndexChanged+=delegate{Filter();};
        list.SelectedIndexChanged+=delegate{change.Enabled=refresh.Enabled && Selected!=null && Selected.Personal;};
        refresh.Click+=delegate{Scan();};export.Click+=delegate{Export();};change.Click+=delegate{Change();};Shown+=delegate{Scan();};
    }
    void Scan(){
        refresh.Enabled=export.Enabled=change.Enabled=false;status.Text="正在读取本机配置…";
        var worker=new BackgroundWorker();
        worker.DoWork+=delegate(object sender,DoWorkEventArgs e){var scan=new Inventory(store);scan.Scan();e.Result=scan;};
        worker.RunWorkerCompleted+=delegate(object sender,RunWorkerCompletedEventArgs e){
            worker.Dispose();if(IsDisposed || Disposing)return;
            refresh.Enabled=true;
            if(e.Error!=null){status.Text="扫描失败："+e.Error.Message;return;}
            var scan=(Inventory)e.Result;rows=scan.Rows;
            issues=String.Join("、",scan.Incomplete);Filter();
        };worker.RunWorkerAsync();
    }
    void Filter(){
        string term=search.Text.Trim();string cat=category.Text;
        visible=rows.Where(r=>(cat=="全部类别" || r.Category==cat) && r.Fields().Any(f=>(f??"").IndexOf(term,StringComparison.OrdinalIgnoreCase)>=0)).ToList();
        list.BeginUpdate();try{
            list.Items.Clear();
            foreach(var r in visible)list.Items.Add(new ListViewItem(r.Fields()){Tag=r});
        }finally{list.EndUpdate();}
        change.Enabled=false;export.Enabled=refresh.Enabled && visible.Count>0;
        if(refresh.Enabled)status.Text="显示 "+visible.Count+" / "+rows.Count+" 项"+(issues==""?"":"；未完整读取："+issues);
    }
    void Change(){
        Entry r=Selected;if(r==null || !r.Personal)return;
        try{
            string hash=store.Fingerprint(r.Location),dest=store.Destination(r,hash);
            string text=(r.Saved?"恢复后，下次登录可能启动此快捷方式。":"停用后，保留原文件供恢复，已运行的程序不受影响。")+
                "\n\n项目："+r.Name+"\n从："+r.Location+"\n到："+dest+"\nSHA-256："+hash+"\n\n不会卸载应用，想用时仍可手动打开。确认这次更改？";
            if(MessageBox.Show(this,text,"先核对变更",MessageBoxButtons.YesNo,MessageBoxIcon.Question,MessageBoxDefaultButton.Button2)!=DialogResult.Yes)return;
            store.Move(r,hash);Scan();
        }catch(Exception ex){MessageBox.Show(this,ex.Message,"未能移动快捷方式");}
    }
    void Export(){
        using(var d=new SaveFileDialog{Filter="CSV 表格 (*.csv)|*.csv",FileName="启动项.csv"}){
            if(d.ShowDialog(this)!=DialogResult.OK)return;
            string tmp=null;
            try{
                tmp=Path.Combine(Path.GetDirectoryName(d.FileName),Guid.NewGuid().ToString("N")+".tmp");
                using(var w=new StreamWriter(tmp,false,new UTF8Encoding(true)))Inventory.Export(w,visible);
                if(File.Exists(d.FileName))File.Replace(tmp,d.FileName,null);else File.Move(tmp,d.FileName);
                tmp=null;status.Text="已导出 "+visible.Count+" 项。表格可能包含本机路径，请妥善保存。";
            }catch(Exception ex){MessageBox.Show(this,ex.Message,"导出失败");}
            finally{if(tmp!=null && File.Exists(tmp))File.Delete(tmp);}
        }
    }
    [STAThread] static void Main(){Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);var args=Environment.GetCommandLineArgs();
        if(args.Length==3){
            try{
                var store=new LinkStore(Environment.GetFolderPath(Environment.SpecialFolder.Startup));
                string name=args[1],key=args[2];bool saved=key!="active";
                if(name!=Path.GetFileName(name)||!name.EndsWith(".lnk",StringComparison.OrdinalIgnoreCase)||(saved&&(key.Length!=64||!key.All(Uri.IsHexDigit))))return;
                var path=saved?Path.Combine(store.Backup,key,name):Path.Combine(store.Root,name);
                var entry=new Entry("",name,"","",path){Personal=true,Saved=saved};
                var hash=store.Fingerprint(path);store.Destination(entry,hash);
                string action=saved?"恢复开机打开":"停止开机打开";
                if(MessageBox.Show(action+"「"+Path.GetFileNameWithoutExtension(name)+"」？\n\n这只改变登录时是否打开。应用不会卸载，想用时仍可手动打开。",action,MessageBoxButtons.YesNo,MessageBoxIcon.Question,MessageBoxDefaultButton.Button2)==DialogResult.Yes)
                    store.Move(entry,hash);
            }catch(Exception ex){MessageBox.Show(ex.Message,"此次更改未完成");}return;
        }
        Application.Run(new ReviewWindow());}
}
}