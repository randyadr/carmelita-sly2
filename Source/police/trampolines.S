.text
.macro prologue3 name, continuation
.global \name
.hidden \name
.type \name,@function
\name:
 push %r15
 push %r14
 push %r13
 jmp \continuation
.size \name,.-\name
.endm
prologue3 native_pose_original,native_pose_continue
prologue3 native_use_original,native_use_continue
prologue3 native_append_original,native_append_continue
prologue3 native_pose_arrest_original,native_pose_arrest_continue
.global native_draw_original
.hidden native_draw_original
.type native_draw_original,@function
native_draw_original:
 push %r12
 push %rbp
 push %rdi
 push %rsi
 jmp native_draw_continue
.size native_draw_original,.-native_draw_original
.global native_stop_original
.hidden native_stop_original
.type native_stop_original,@function
native_stop_original:
 push %r13
 push %r12
 push %rbp
 jmp native_stop_continue
.size native_stop_original,.-native_stop_original
.global native_scene_take_original
.hidden native_scene_take_original
.type native_scene_take_original,@function
native_scene_take_original:
 push %rbx
 sub $0x20,%rsp
 jmp native_scene_take_continue
.size native_scene_take_original,.-native_scene_take_original
.global ob_shop_stub
.hidden ob_shop_stub
.type ob_shop_stub,@function
ob_shop_stub:
 /* Branch reached after original prologue reserves MS shadow space. */
 mov %rbx,%rcx
 call ob_shop_description
 jmp native_shop_continue
.size ob_shop_stub,.-ob_shop_stub
.section .note.GNU-stack,"",@progbits
.text
.global guide_orbit
.hidden guide_orbit
.type guide_orbit,@function
guide_orbit:
 /* At CPFOLLOW::Update+0x1fc1, R14 is CMJOY const*, RCX is the
    player, and the caller's local camera sphere starts at RSP+150h. */
 lea 0x158(%rsp),%rdx
 mov %r14,%r8
 jmp guide_follow
.size guide_orbit,.-guide_orbit
.text
/* The advance pass consumes XMM11 as a delta. XMM8 holds frame time.
 * RDI points to the active ASEGA. Next instruction clears XMM3. */
.global travel_step
.hidden travel_step
travel_step:
 cmpb $0,native_pup+0x59(%rip)
 jne 1f
 /* Match the 580-unit high jump. Keep the landing frames for contact.
  * XMM3 is scratch at this site. Keep RAX (ASEGD) intact. */
 push %rcx
 mov native_pup+0x50(%rip),%rcx
 test %rcx,%rcx
 je 2f
 cmpl $509696,0x40(%rcx)
 jne 2f
 cmpl $4,native_pup+0x5c(%rip)
 jne 2f
 pop %rcx
 movss .Lend_air(%rip),%xmm11
 subss 0x20(%rdi),%xmm11
 movss .Lair_rate(%rip),%xmm3
 mulss %xmm8,%xmm3
 minss %xmm3,%xmm11
 jmp 3f
2:
 pop %rcx
 mulss %xmm8,%xmm11
 ret
1:
 movss .Lloaded(%rip),%xmm11
 subss 0x20(%rdi),%xmm11
 minss %xmm8,%xmm11
3:
 xorps %xmm3,%xmm3
 maxss %xmm3,%xmm11
 ret
.Lloaded: .float 0.20

.Lend_air: .float 1.2333333333
.Lair_rate: .float 0.86

/* JOBCOMPANION::PlanFollow keeps its job in RBX at the nav call. */
.text
.global gang_path_entry
.hidden gang_path_entry
.type gang_path_entry,@function
gang_path_entry:
 sub $40,%rsp
 mov %rbx,32(%rsp)
 call gang_path
 add $40,%rsp
 ret
.size gang_path_entry,.-gang_path_entry
