#!/bin/bash
# Baut das TPM des Kernels mit Speicherprüfung als normales Programm, vergleicht es über tpm2-tools mit OpenSSL und verändert die dabei aufgezeichneten Befehle zufällig.
# Aufruf: tpm_host.sh [Sekunden zufälliger Befehle]   Braucht build/tpm und build/bearssl, tpm2-tools und openssl.
set -e; cd "$(dirname "$0")"; ORT=$PWD; R=$ORT/../build/tpm; T=$ORT/../src/tpm; B=$ORT/../build/bearssl; O=$(mktemp -d); DAUER=${1:-45}; F="-std=gnu11 -w -g -O1 -fsanitize=address,undefined -fno-sanitize=shift"
INC="-I$T -I$T/.. -I$R/tpm/include -I$R/tpm/include/public -I$R/tpm/include/public/prototypes -I$R/tpm/include/private -I$R/tpm/include/private/prototypes -I$R/tpm/include/platform_interface -I$R/tpm/cryptolibs/common/include -I$R/tpm/cryptolibs/TpmBigNum/include -I$R/Platform/include -I$B/inc -I$B/src"
DEF="-DHASH_LIB=Bear -DSYM_LIB=Bear -DMATH_LIB=TpmBigNum -DBN_MATH_LIB=Bear -DDEBUG=0"
{ find $R/tpm/src -path '*/X509' -prune -o -name '*.c' -print; find $R/tpm/cryptolibs/TpmBigNum -name '*.c'; echo $T/math.c; echo $T/plat.c; } | xargs -P"$(nproc)" -I{} sh -c "gcc $F $INC $DEF -c {} -o $O/\$(basename {} .c).o"
L="$O/*.o $(ls $B/src/{hash,symcipher,ec,int,codec,rand,mac}/*.c | grep -v "x86ni\|pwr8\|sse2\|pclmul\|sysrng")"
gcc $F $INC tpm_host.c $L -o $O/tpm_host & gcc $F $INC tpm_fuzz.c $L -o $O/tpm_fuzz & wait %1; wait %2
export REC=$O/befehle; H=$O/tpm_host
D=$O/lauf; rm -rf $D; mkdir -p $D; cd $D; export ASAN_OPTIONS=detect_leaks=0 TPM2TOOLS_TCTI="cmd:$H -r $D/sock"
$H $D/nv $D/sock 2>$D/srv & P=$!; trap 'kill $P 2>/dev/null || true; [ ! -e $D/srv ] || grep -v misaligned $D/srv | head -20' EXIT; sleep 1
t(){ local s=$(date +%s%N); "$@" >out 2>err || { echo "FEHLER: $*"; cat out err|head -20; exit 1; }; printf '%5d ms  %s\n' $((($(date +%s%N)-s)/1000000)) "$(echo $*|cut -c1-90)"; }
f(){ tpm2_flushcontext -t >/dev/null 2>&1;tpm2_flushcontext -l >/dev/null 2>&1;true; }
n(){ if "$@" >out 2>err; then echo "UNERWARTET ERFOLGREICH: $*"; exit 1; fi; echo "         abgelehnt: $(echo $*|cut -c1-70)"; }
t tpm2_startup -c
t tpm2_selftest -f
t tpm2_getcap properties-fixed; grep -A2 "VENDOR_STRING\|MANUFACTURER" out|grep value
t tpm2_getcap pcrs; cat out
for g in sha1 sha256 sha384 sha512; do echo hallo >m; t tpm2_hash -g $g -o h.bin m; [ "$(od -An -tx1 -v h.bin|tr -d ' \n')" = "$(${g}sum m|cut -d' ' -f1)" ]; done
Z=$(printf %064d 0); t tpm2_pcrextend 7:sha256=$(sha256sum m|cut -d' ' -f1); t tpm2_pcrread sha256:7; W=$( (head -c32 /dev/zero; openssl dgst -sha256 -binary m)|sha256sum|cut -d' ' -f1); grep -qi $W out
for A in rsa2048 rsa3072 ecc256 ecc384; do
 t tpm2_createprimary -C o -g sha256 -G ecc256 -c p.ctx
 t tpm2_create -C p.ctx -G $A -u k.pub -r k.priv -a 'fixedtpm|fixedparent|sensitivedataorigin|userwithauth|sign|decrypt' ; f
 t tpm2_load -C p.ctx -u k.pub -r k.priv -c k.ctx; f
 t tpm2_readpublic -c k.ctx -f pem -o k.pem; f; openssl pkey -pubin -in k.pem -noout
 case $A in rsa*) for sc in rsassa rsapss; do t tpm2_sign -c k.ctx -g sha256 -s $sc -f plain -o sig m; f; [ $sc = rsassa ]&&X=""||X="-sigopt rsa_padding_mode:pss"; openssl dgst -sha256 -verify k.pem $X -signature sig m; done
   openssl pkeyutl -encrypt -pubin -inkey k.pem -pkeyopt rsa_padding_mode:oaep -pkeyopt rsa_oaep_md:sha256 -in m -out c; t tpm2_rsadecrypt -c k.ctx -s oaep -o d c; f; cmp d m;
   t tpm2_rsaencrypt -c k.ctx -s oaep -o c m; f; t tpm2_rsadecrypt -c k.ctx -s oaep -o d c; f; cmp d m;
   for k in 1 2 3; do python3 -c "import sys;b=bytearray(open('c','rb').read());b[-$k*40]^=1;open('c2','wb').write(b)"; n tpm2_rsadecrypt -c k.ctx -s oaep -o d c2; f; done;;
  ecc*) t tpm2_sign -c k.ctx -g sha256 -s ecdsa -f plain -o sig m; f; openssl dgst -sha256 -verify k.pem -signature sig m
   t tpm2_ecdhkeygen -c k.ctx -u e.pub -o z1; f; t tpm2_ecdhzgen -c k.ctx -u e.pub -o z2; f; cmp z1 z2;; esac
 t tpm2_sign -c k.ctx -g sha256 -o sig.t m; f; t tpm2_verifysignature -c k.ctx -g sha256 -m m -s sig.t; f; echo x>m2; n tpm2_verifysignature -c k.ctx -g sha256 -m m2 -s sig.t; f
done
# Geheimnis an PCR 7 binden: nur mit unverändertem PCR lesbar
tpm2_pcrread sha256:7 -o pcr.bin >/dev/null; t tpm2_createpolicy --policy-pcr -l sha256:7 -L pol; echo geheim >s
t tpm2_create -C p.ctx -L pol -i s -u s.pub -r s.priv; f; t tpm2_load -C p.ctx -u s.pub -r s.priv -c s.ctx; f
t tpm2_unseal -c s.ctx -p pcr:sha256:7 -o s2; f; cmp s s2; tpm2_pcrextend 7:sha256=$(sha256sum m|cut -d' ' -f1); n tpm2_unseal -c s.ctx -p pcr:sha256:7; f
for L in 128 256; do t tpm2_create -C p.ctx -G aes${L}cfb -u a.pub -r a.priv; f; t tpm2_load -C p.ctx -u a.pub -r a.priv -c a.ctx; f; head -c 1000 /dev/urandom >b; head -c16 /dev/urandom >iv; t tpm2_encryptdecrypt -c a.ctx -t iv -o e b; f; t tpm2_encryptdecrypt -d -c a.ctx -t iv -o b2 e; f; cmp b b2; done
t tpm2_create -C p.ctx -G hmac -u h.pub -r h.priv; f; t tpm2_load -C p.ctx -u h.pub -r h.priv -c h.ctx; f; t tpm2_hmac -c h.ctx -o hm m; f
t tpm2_nvdefine 0x1500016 -C o -s 32 -a "ownerread|ownerwrite|authread|authwrite"; head -c32 /dev/urandom >nvd; t tpm2_nvwrite 0x1500016 -C o -i nvd
t tpm2_createek -c 0x81010001 -G rsa -u ek.pub; f; t tpm2_createak -C 0x81010001 -c ak.ctx -G ecc -g sha256 -s ecdsa -u ak.pem -f pem -n ak.name; f
t tpm2_quote -c ak.ctx -l sha256:0,1,7 -q abcd -m q.msg -s q.sig -o q.pcr -g sha256; f; t tpm2_checkquote -u ak.pem -m q.msg -s q.sig -f q.pcr -g sha256 -q abcd
f; printf '\x80\x01\0\0\0\x0e\0\0\x01\x86\0\0\0\x0b' | tpm2_send >seq; S=$(od -An -tx1 -j10 -N4 seq|tr -d ' '); echo "Folge 0x$S"; [ $S = 80000000 ]
printf '\x80\x02\0\0\0\x2c\0\0\x01\x48\x80\0\0\0\x40\0\0\x07\0\0\0\x12\x40\0\0\x09\0\0\0\0\0\x40\0\0\x09\0\0\0\0\0\0\0\0\x10' | tpm2_send >cer || true; od -An -tx1 -N10 cer; [ "$(od -An -tx1 -j6 -N4 cer|tr -d ' ')" != 00000000 ]
t tpm2_getrandom 32 --hex; cat out;echo
# Neustart: dauerhafte Objekte bleiben
t tpm2_shutdown -c; kill $P; sleep .3; $H $D/nv $D/sock 2>>$D/srv & P=$!; sleep 1; t tpm2_startup -c; t tpm2_nvread 0x1500016 -C o -s 32 -o nv2; cmp nvd nv2; t tpm2_readpublic -c 0x81010001 -o ek2; cmp ek2 ek.pub
kill $P
unset REC; for k in 1 2 3 4; do $O/tpm_fuzz $O/befehle $k$RANDOM $DAUER >$O/f$k 2>&1 & done; wait $(jobs -p) || true
for k in 1 2 3 4; do grep Befehle $O/f$k || { tail -n 30 $O/f$k; exit 1; }; ! grep -q "ERROR: Addr" $O/f$k; done; rm -rf $O; echo ALLES IN ORDNUNG
