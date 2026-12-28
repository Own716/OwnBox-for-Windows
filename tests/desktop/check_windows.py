import pefile as pe
import pathlib,sys,collections
root=pathlib.Path(sys.argv[1]) if len(sys.argv)>1 else pathlib.Path('OwnBox')
assert (root/'OwnBox.exe').is_file() and (root/'OwnBoxCore.exe').is_file()
assert (root/'platforms/qwindows.dll').is_file()
files={p.name.lower():p for p in root.rglob('*') if p.suffix.lower() in ('.dll','.exe')}
libs=collections.defaultdict(set)
want=[]
for n,p in sorted(files.items()):
 f=pe.PE(str(p),fast_load=True,max_symbol_exports=65536)
 assert f.FILE_HEADER.Machine==0x8664,n
 f.parse_data_directories(directories=[pe.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_'+t] for t in ('IMPORT','EXPORT','DELAY_IMPORT')+ (('RESOURCE',) if n=='ownbox.exe' else ())])
 if n=='ownbox.exe':
  entries=f.FileInfo[0][0].StringTable[0].entries
  for k in ['InternalName','OriginalFilename','ProductName','FileDescription','ProductVersion','CompanyName']:
   val=entries[k.encode()].decode()
   print(k,val)
   assert val==dict(ProductVersion="1.4.7.0",OriginalFilename="OwnBox.exe").get(k,"OwnBox"),k
  assert any(d.id==pe.RESOURCE_TYPE['RT_GROUP_ICON'] for d in f.DIRECTORY_ENTRY_RESOURCE.entries)
  assert f.OPTIONAL_HEADER.Subsystem==2
 if hasattr(f,'DIRECTORY_ENTRY_EXPORT'):
  for sym in f.DIRECTORY_ENTRY_EXPORT.symbols:
   libs[n].update([sym.name,sym.ordinal])
 for desc in getattr(f,'DIRECTORY_ENTRY_IMPORT',[])+getattr(f,'DIRECTORY_ENTRY_DELAY_IMPORT',[]):
  mod=desc.dll.decode().lower()
  for sym in desc.imports: want.append((n,mod,sym.name or sym.ordinal))
 f.close()
ext=sorted({dll for src,dll,sym in want if dll not in files})
print(len(files),'x64 PE files, remaining Windows dependencies:',', '.join(ext))
bad=[(src,dll,sym) for src,dll,sym in want if dll in files and sym not in libs[dll]]
print(sum(1 for src,dll,sym in want if dll in files),'imports from included DLLs, unresolved:',len(bad))
for item in bad[:10]: print(item)
if bad:sys.exit(1)
