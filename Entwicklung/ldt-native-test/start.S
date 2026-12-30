/* Standard MIPS o32 process entry using uClibc __uClibc_main ABI.
 * Our own minimal startup, no firmware bytes copied. */
.set noreorder
.abicalls
.text
.globl _start
.ent _start
_start:
    lui $gp,%hi(_gp)
    addiu $gp,$gp,%lo(_gp)
    move $ra,$zero
    lui $a0,%hi(main)
    addiu $a0,$a0,%lo(main)
    lw $a1,0($sp)
    addiu $a2,$sp,4
    li $t1,-8
    and $sp,$sp,$t1
    addiu $sp,$sp,-32
    lui $a3,%hi(jw_noop)
    addiu $a3,$a3,%lo(jw_noop)
    sw $a3,16($sp)
    sw $v0,20($sp)
    sw $sp,24($sp)
    lw $t9,%call16(__uClibc_main)($gp)
    jalr $t9
    nop
1:  b 1b
    nop
.end _start
.ent jw_noop
jw_noop:
    jr $ra
    nop
.end jw_noop
