.text
.globl grid_open_menu_original
.hidden grid_open_menu_original
.type grid_open_menu_original,@function
grid_open_menu_original:
 push %rbx
 sub $0x20,%rsp
 jmp grid_open_menu_resume
.size grid_open_menu_original,.-grid_open_menu_original
.globl grid_update_menu_original
.hidden grid_update_menu_original
.type grid_update_menu_original,@function
grid_update_menu_original:
 push %r15
 push %r14
 push %r13
 jmp grid_update_menu_resume
.size grid_update_menu_original,.-grid_update_menu_original
/* ResetScreenObjs: five displaced bytes (four pushes), then the original push RBX
 * and body. Preserve Win64 entry arguments and stack/nonvolatile registers. */
.globl grid_reset_screens_original
.hidden grid_reset_screens_original
.type grid_reset_screens_original,@function
grid_reset_screens_original:
 push %r12
 push %rbp
 push %rdi
 push %rsi
 jmp grid_reset_screens_resume
.size grid_reset_screens_original,.-grid_reset_screens_original
/* Exact six displaced pushes at CPcCarmGadgetGrid::Draw. No instruction
 * references data or flags. The continuation owns their matching pops. */
.globl grid_native_original
.hidden grid_native_original
.type grid_native_original,@function
grid_native_original:
 push %r15
 push %r14
 push %r13
 jmp grid_native_resume
.size grid_native_original,.-grid_native_original
.section .note.GNU-stack,"",@progbits
