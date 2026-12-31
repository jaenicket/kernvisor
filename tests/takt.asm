; Kleines Testsystem für takt_test.py: zählt die Takte des Zeitgebers (200 je Sekunde) und vergleicht sie mit der Echtzeituhr.
; Zeile A: Takte in zehn Sekunden. Zeile B: dasselbe, wenn die Bearbeitung eines Taktes mehrfach so lange dauert wie der Abstand,
; dahinter die Fortschritte des Hauptprogramms. Zeile A wiederholt sich, die Zahl davor zählt die Durchgänge.
org 0x7C00
bits 16
start:  jmp 0:go
go:     xor ax,ax
        mov ds,ax
        mov ss,ax
        mov sp,0x7C00
        mov ax,3
        int 0x10
        cli
        mov word [8*4],tick
        mov word [8*4+2],0
        mov al,0x34             ; Kanal 0, Betriebsart 2
        out 0x43,al
        mov al,5966&255
        out 0x40,al
        mov al,5966>>8
        out 0x40,al
        mov al,0xFE             ; nur IRQ 0
        out 0x21,al
        mov dword [slow],0
        sti
        call edge               ; Schleifen je Sekunde messen, daraus die Dauer von zwei Takten
        xor ebx,ebx
        call sec
        mov dl,al
.m:     inc ebx
        in al,0x80
        call sec
        cmp al,dl
        je .m
        shr ebx,4               ; mehrere Takte lang
        mov [cal],ebx
        mov si,ready
        call puts
main:   inc dword [round]
        mov dword [slow],0
        mov byte [tag],'A'
        call phase
        cmp dword [round],1     ; Zeile B nur im ersten Durchgang
        jne main
        mov eax,[cal]
        mov [slow],eax
        mov byte [tag],'B'
        call phase
        jmp main
phase:  call edge
        cli
        mov dword [n],0
        sti
        xor ebp,ebp
        mov cx,10
.s:     call sec
        mov dl,al
.w:     inc ebp
        call sec
        cmp al,dl
        je .w
        loop .s
        mov eax,[n]
        push eax
        mov dword [slow],0
        mov eax,[round]
        call num
        mov al,[tag]
        call putc
        pop eax
        call num
        mov eax,ebp
        call num
        mov si,crlf
        jmp puts
edge:   call sec
        mov dl,al
.e:     call sec
        cmp al,dl
        je .e
        ret
sec:    cli                     ; Sekunde der Uhr, nie mitten im Umschalten
        mov al,10
        out 0x70,al
        in al,0x71
        test al,0x80
        jnz .b
        xor al,al
        out 0x70,al
        in al,0x71
        sti
        nop
        ret
.b:     sti
        nop
        jmp sec
tick:   push eax
        inc dword [n]
        mov eax,[slow]
        test eax,eax
        jz .d
.l:     push ax
        in al,0x80
        pop ax
        dec eax
        jnz .l
.d:     mov al,0x20
        out 0x20,al
        pop eax
        iret
num:    mov ebx,10              ; dezimal mit Leerzeichen
        push word 0
.d:     xor edx,edx
        div ebx
        add dl,'0'
        push dx
        test eax,eax
        jnz .d
.o:     pop ax
        test al,al
        jz .z
        call putc
        jmp .o
.z:     mov al,' '
putc:   mov ah,0x0E
        xor bx,bx
        int 0x10
        ret
puts:   lodsb
        test al,al
        jz .r
        call putc
        jmp puts
.r:     ret
ready:  db 'BEREIT'
crlf:   db 13,10,0
slow:   dd 0
cal:    dd 0
n:      dd 0
round:  dd 0
tag:    db 0
        times 2048-($-$$) db 0
