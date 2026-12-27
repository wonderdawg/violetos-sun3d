from pathlib import Path
import hashlib,json,os,sys,types,shutil
os.umask(0o077)
root=Path(__file__).resolve().parent
if len(sys.argv)!=3:sys.exit("usage: python3 build.py VIOLETOS_SDK CAPTURES_PARENT")
osroot,captures=(Path(x).resolve() for x in sys.argv[1:])
meta=json.loads((root/'release.json').read_text());slug=meta['game'];ident=meta['package']
os.environ['VIOLET_'+slug.replace('-','_').upper()]=str(root/'inputs'/slug/'reference')
os.environ['VIOLET_W4_DECODER']=str(root/'inputs/decoder/gpu_mesh_layout.rs')
os.environ['VIOLET_KIT_CACHE']=str(root/'build/cache')
sys.path[:0]=[str(osroot/'image/packages'),str(root/'tools/vulkan/game-kit')]
(root/'build').mkdir(exist_ok=True)
for name in ('record','check'):shutil.copytree(captures/name,root/'build'/name,dirs_exist_ok=True)
shutil.copytree(root/'service',root/'build/service',dirs_exist_ok=True)
import sign,kit,capture
point=sign.public_point(root/'vulkan-games.pub.pem')
assert hashlib.sha256(point).hexdigest()=='2f504731a29359d52fa1260672a2787f6fdc33083a3b67be3b90df974909b2b1'
capture._trust=lambda:types.SimpleNamespace(identity=lambda:(None,point),package_sign=sign)
program=(root/'build/service/program.vkm').read_bytes()
assert hashlib.sha256(program).hexdigest()==meta['gpu_program_sha256']
capture.verify_signature(program)
(root/'build/service/compiler-public.bin').write_bytes(point)
game=kit.Game(root/'tools/vulkan'/slug,root/'build')
kit.phone(game);kit.verify(game)

bundle=root/'build/app'/(ident+'.vbdl')
if hashlib.sha256(bundle.read_bytes()).hexdigest()!=meta['artifact']['sha256']:
 sys.exit("Build differs from staged release")
print("Reproduced staged release",meta['artifact']['sha256'])
