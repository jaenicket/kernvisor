#!/usr/bin/env python3
"""Baut das Systemabbild (BIOS- und UEFI-Start) und die Installations-ISO."""
import os,struct,subprocess,sys,shutil,tempfile
root=os.path.dirname(os.path.abspath(__file__));os.chdir(root)
B='build';SECT=512;IMG=135168;ESP=4096;CORE=2048
def run(*a):subprocess.run(a,check=True)
kern,gk,gi='src/kernvisor.elf',f'{B}/guest-kernel',f'{B}/guest-initrd'
def entry(title,args,mods):
    return f'menuentry "{title}" {{\n  multiboot2 /kernvisor/kernvisor.elf {args}\n'+''.join(f'  module2 /kernvisor/{f} {n}\n' for f,n in mods)+'}\n'
guest=[(f,f) for f in('guest-kernel','guest-initrd','guest-bios','guest-vgabios','guest-uefi','guest-sbkeys')]
head='insmod all_video\ninsmod gfxterm\nset gfxmode=auto\nset timeout=5\nset default=0\nset menu_color_highlight=white/blue\n'
disk_cfg=head+entry('KernVisor starten','mode=run',guest)+entry('KernVisor starten (mit serieller Konsole)','mode=run serial'+os.environ.get('KV_ARGS',''),guest)
dflt=os.environ.get('KV_DEFAULT','0')                                      # nur für automatische Tests
inst=[('system.img','system-image')]
iso_cfg=head.replace('timeout=5','timeout=15' if dflt=='0' else 'timeout=0').replace('default=0','default='+dflt)+entry('KernVisor installieren','mode=install',inst)+entry('KernVisor ohne Installation ausprobieren','mode=live',guest)\
  +entry('KernVisor installieren (mit serieller Konsole)','mode=install serial',inst)+entry('KernVisor ausprobieren (mit serieller Konsole)','mode=live serial'+os.environ.get('KV_ARGS',''),guest)
t=tempfile.mkdtemp()
open(f'{t}/grub.cfg','w').write(disk_cfg)
early='search --no-floppy --set=root --file /kernvisor/system-id-%s\nset prefix=($root)/kernvisor\nconfigfile /kernvisor/grub.cfg\n'
sid=os.urandom(4).hex();open(f'{t}/early.cfg','w').write(early%sid)
mods='part_gpt fat normal multiboot2 search search_fs_file configfile all_video gfxterm font test echo reboot halt'.split()
run('grub-mkimage','-O','x86_64-efi','-p','/kernvisor','-c',f'{t}/early.cfg','-o',f'{t}/bootx64.efi',*mods,'efi_gop')
run('grub-mkimage','-O','i386-pc','-p','/kernvisor','-c',f'{t}/early.cfg','-o',f'{t}/core.img',*mods,'biosdisk','vbe','vga')
esp=f'{t}/esp.img';open(esp,'wb').truncate((IMG-ESP)*SECT)
run('mkfs.fat','-F','32','-s','1','-n','KERNVISOR','-h',str(ESP),esp)
run('mmd','-i',esp,'::/EFI','::/EFI/BOOT','::/kernvisor')
for s,d in((f'{t}/bootx64.efi','EFI/BOOT/BOOTX64.EFI'),(kern,'kernvisor/kernvisor.elf'),(gk,'kernvisor/guest-kernel'),(gi,'kernvisor/guest-initrd'),(f'{B}/guest-bios','kernvisor/guest-bios'),(f'{B}/guest-vgabios','kernvisor/guest-vgabios'),(f'{B}/guest-uefi','kernvisor/guest-uefi'),(f'{B}/guest-sbkeys','kernvisor/guest-sbkeys'),(f'{t}/grub.cfg','kernvisor/grub.cfg'),(f'{t}/early.cfg',f'kernvisor/system-id-{sid}')):run('mcopy','-i',esp,s,'::/'+d)
core=bytearray(open(f'{t}/core.img','rb').read());assert len(core)<=(ESP-CORE)*SECT
struct.pack_into('<QHH',core,0x1F4,CORE+1,(len(core)+511)//512-1,0x820)   # Blockliste des GRUB-Startsektors
boot=bytearray(open('/usr/lib/grub/i386-pc/boot.img','rb').read());struct.pack_into('<Q',boot,0x5C,CORE)
boot[0x66:0x68]=b'\x90\x90'                                                # Laufwerksnummer der Firmware prüfen (wie grub-bios-setup)
img=bytearray(IMG*SECT);img[:512]=boot;img[CORE*SECT:CORE*SECT+len(core)]=core;img[ESP*SECT:]=open(esp,'rb').read()
iso=f'{B}/iso';shutil.rmtree(iso,ignore_errors=True);os.makedirs(iso+'/boot/grub');os.makedirs(iso+'/kernvisor')
open(iso+'/kernvisor/system.img','wb').write(img);open(iso+'/boot/grub/grub.cfg','w').write(iso_cfg)
for f in(kern,gk,gi,f'{B}/guest-bios',f'{B}/guest-vgabios',f'{B}/guest-uefi',f'{B}/guest-sbkeys'):shutil.copy(f,iso+'/kernvisor/')
shutil.copy(f'{B}/bearssl/LICENSE.txt',iso+'/kernvisor/LIZENZ-BearSSL.txt');shutil.copy(f'{B}/guest-uefi-lizenz.txt',iso+'/kernvisor/LIZENZ-OVMF.txt');shutil.copy(f'{B}/tpm/LICENSE',iso+'/kernvisor/LIZENZ-TPM.txt');shutil.copy('README.md',iso+'/README.md')
out=sys.argv[1] if len(sys.argv)>1 else f'{B}/kernvisor.iso'
run('grub-mkrescue','-o',out,iso,'--','-volid','KERNVISOR');shutil.rmtree(t);print(out,os.path.getsize(out)//1048576,'MiB')
