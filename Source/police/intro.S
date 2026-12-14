/* The intro owns its presentation independently of the gameplay replacement
 * preference. These four callers originally compared s_fCarmDefault with 0.
 * Preserve every general/vector register; return only equivalent condition
 * flags for (saved_default || FTitleWorld()). FTitleWorld itself is exactly
 * s_ploTitle != nullptr in the matched native image.
 *
 * This does not write settings, request a different gameplay character, or
 * override the existing world-unload cleanup. All native spawn/step branches
 * and the authored intro placement/animation continue unchanged.
 */
.text
.p2align 4
.global intro_default_cmp
.hidden intro_default_cmp
.type intro_default_cmp,@function
intro_default_cmp:
    cmpb $0, intro_saved_default(%rip)
    jne 1f
    cmpq $0, intro_title_object(%rip)
1:  ret
.size intro_default_cmp, .-intro_default_cmp
.section .note.GNU-stack,"",@progbits
