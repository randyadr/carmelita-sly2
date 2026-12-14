.text
.hidden mg90_set_menu_resume,mg90_icons_resume,mg90_script_resume
.globl mg90_original_set_menu
.hidden mg90_original_set_menu
.type mg90_original_set_menu,@function
mg90_original_set_menu:
    push %r15
    push %r14
    push %r13
    jmp mg90_set_menu_resume
.globl mg90_original_icons
.hidden mg90_original_icons
.type mg90_original_icons,@function
mg90_original_icons:
    push %r15
    push %r14
    push %r13
    jmp mg90_icons_resume
.globl mg90_original_script
.hidden mg90_original_script
.type mg90_original_script,@function
mg90_original_script:
    push %r15
    push %r14
    push %r13
    jmp mg90_script_resume
.section .note.GNU-stack,"",@progbits
