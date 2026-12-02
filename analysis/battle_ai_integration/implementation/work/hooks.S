.syntax unified
.cpu arm946e-s
.thumb
.section .guard,"ax",%progbits
.balign 4
.global overlay_guard, replacement_guard
.type replacement_guard,%function
.type overlay_guard,%function
.thumb_func
replacement_guard:
.thumb_func
overlay_guard:
    push {r0,r1,r2,r3,r4,lr}
    mov r4,lr
    movs r0,r4
    lsrs r0,#2
    eors r4,r0
    lsrs r4,#5
    movs r0,#14
    ands r4,r0
    adr r0,original_table_bias
    ldrh r4,[r0,r4]
    lsls r4,r4,#2
    adds r4,#1
original_base:
    add r4,pc
    bl native_overlay_mode
    cmp r0,#0
    bne 1f
    ldr r4,dispatcher_pointer
1:  ldr r0,[sp,#20]
    mov lr,r0
original_table_bias:
    str r4,[sp,#20]
    pop {r0,r1,r2,r3,r4,pc}
.balign 4
original_targets:
    /* ((LR ^ (LR >> 2)) >> 6) & 7 gives indices 2..7.
       original_base must be 02199FDC, with PC = 02199FE0. */
    .hword (0x021B638C-0x02199FE0)/4, (0x021B632C-0x02199FE0)/4
    .hword (0x0219F7EC-0x02199FE0)/4, (0x021A6794-0x02199FE0)/4
    .hword (0x021BC32C-0x02199FE0)/4, (0x021B5538-0x02199FE0)/4
.balign 4
dispatcher_pointer:
    .word addon_dispatch

.section .text.dispatch,"ax",%progbits
.balign 4
.global addon_dispatch
.type addon_dispatch,%function
.thumb_func
addon_dispatch:
    push {r4,r5}
    mov r4,lr
    movs r5,r4
    lsrs r5,#2
    eors r4,r5
    lsrs r4,#4
    movs r5,#28
    ands r4,r5
    adr r5,addon_pointer_table
    ldr r4,[r5,r4]
    mov ip,r4
    pop {r4,r5}
    bx ip
.balign 4
addon_pointer_table:
    .word 0,0,wrap_replacement,wrap_pivot_candidates
    .word wrap_complete_inputs,wrap_yawn,appearance_shim,wrap_original_ai
.size addon_dispatch, .-addon_dispatch
.global appearance_shim
.type appearance_shim,%function
.thumb_func
appearance_shim:
    movs r2,r5
    ldr r3,appearance_pointer
    bx r3
.balign 4
appearance_pointer:
    .word wrap_appearance
.size appearance_shim, .-appearance_shim

.balign 4
.global prevention_create_shim
.type prevention_create_shim,%function
.thumb_func
prevention_create_shim:
    ldr r3,prevention_create_pointer
    bx r3
.balign 4
prevention_create_pointer:
    .word wrap_prevention_create

.global prevention_score_shim
.type prevention_score_shim,%function
.thumb_func
prevention_score_shim:
    push {r0,r1,r2,r3,r4,lr}
    mov r4,ip
    adds r0,r5,#0
    bl prevention_scores
    mov ip,r4
    ldr r0,[sp,#20]
    mov lr,r0
    pop {r0,r1,r2,r3,r4}
    add sp,#4
    /* The two displaced instructions; the second sets native flags. */
    adds r0,r5,#0
    adds r0,#0x44
    bx lr

.balign 4
.global sleep_begin_shim
.type sleep_begin_shim,%function
.thumb_func
sleep_begin_shim:
    ldr r3, sleep_begin_pointer
    bx r3
.balign 4
sleep_begin_pointer:
    .word sleep_begin_view
.size sleep_begin_shim, .-sleep_begin_shim

.balign 4
.global acrobatics_damage_shim
.type acrobatics_damage_shim,%function
.thumb_func
acrobatics_damage_shim:
    push {r3}
    ldr r3, acrobatics_damage_pointer
    mov ip,r3
    pop {r3}
    bx ip
.balign 4
acrobatics_damage_pointer:
    .word r17_ai_damage
.size acrobatics_damage_shim, .-acrobatics_damage_shim

.balign 4
.global r17_type_shim
.type r17_type_shim,%function
.thumb_func
r17_type_shim:
    push {r3}
    ldr r3, r17_type_pointer
    mov ip,r3
    pop {r3}
    bx ip
.balign 4
r17_type_pointer:
    .word r17_ai_type
.size r17_type_shim, .-r17_type_shim
