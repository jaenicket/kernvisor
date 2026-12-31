# Weboberfläche als Datenblock im Kernel, siehe web.c
.section .rodata
.globl page,page_end
page: .incbin "page.html"
page_end:
.section .note.GNU-stack,"",@progbits
