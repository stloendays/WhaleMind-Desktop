import csv, os, pathlib, subprocess, sys, tempfile

exe = os.path.abspath(sys.argv[1])
headers = ['机构','公开来源','回复状态','最小工作批量（kg）','承诺净交付量（kg）','可用时间','设备工时费','检测费','清洗费','废料处理费','币种','税费口径','备注','合格净交付量（kg）','含税总额','服务范围']
sample = [
 ['A，上海','https://example.com','已回复','','50','','','','','','CNY','含税','包含逗号, 和\n换行','40','4000','P1'],
 ['B "海川"','https://example.com','已回复','','','','','','','','CNY','INCLUDED','','50','4500','P1'],
 ['C','https://example.com','已回复','','','','','','','','CNY','含税','','50','4800','P1'],
]
def write(f,h,rows):
 with f.open('w', encoding='utf-8-sig', newline='') as out:
  w=csv.writer(out);w.writerow(h);w.writerows(rows)
def run(f,rc,*needle,arg='50'):
 p=subprocess.run([exe,str(f),arg],capture_output=True,encoding='utf-8',check=False)
 assert p.returncode==rc, (p.returncode,p.stdout,p.stderr)
 for v in needle: assert v in p.stdout+p.stderr,(v,p.stdout,p.stderr)
 return p.stdout
def variant(col,val):
 q=[r[:] for r in sample];q[2][col]=val;return q

with tempfile.TemporaryDirectory() as t:
 f=pathlib.Path(t)/'报价 表.csv'
 write(f,headers,sample)
 a=run(f,0,'A，上海：未达到','100.00 CNY/kg','1. B "海川" | 90.00','2. C | 96.00')
 write(f,headers,variant(-1,'P2'))
 run(f,4,'没有统一服务范围')
 write(f,headers,variant(10,'USD'))
 run(f,4,'没有统一服务范围')
 write(f,headers,variant(-3,''))
 run(f,4,'合格净交付量缺失')
 write(f,headers,variant(11,'不含税'))
 run(f,4,'与不含税标记冲突')
 write(f,headers,variant(-2,'=1+2'))
 run(f,4,'报价总额缺失或无效')
 write(f,headers[:13],[r[:13] for r in sample])
 run(f,3,'缺少列')
 write(f,headers+['Total quote'],[r+['0'] for r in sample])
 run(f,3,'重复标题')
 write(f,headers,sample)
 run(f,2,'目标须',arg='0')
 run(f,2,'目标须',arg='1e3')
 en=['Facility','Public source','Response status','Minimum working batch (kg)','Net deliverable (kg)','Availability','Equipment time','Testing','Cleaning','Waste handling','Currency','Tax treatment','Notes','Accepted net delivery (kg)','Tax-inclusive total','Service scope']
 write(f,en,sample)
 run(f,0,'90.00 CNY/kg')
 f.write_bytes((',' .join(headers)+'\r\n').encode()+b'\xFF,\r\n')
 run(f,3,'列数不一致')
 write(f,headers,sample)
 with f.open('ab') as out: out.write(b'"unterminated')
 run(f,3,'格式错误')
 with f.open('ab') as out: out.write(b'"')
 run(f,3,'列数不一致')
 print('14 regression checks passed')
