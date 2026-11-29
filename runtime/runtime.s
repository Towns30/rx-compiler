	.attribute	4, 16
	.attribute	5, "rv32i2p1_m2p0_zmmul1p0"
	.file	"runtime.c"
	.text
	.globl	__rx_alloc                      # -- Begin function __rx_alloc
	.p2align	2
	.type	__rx_alloc,@function
__rx_alloc:                             # @__rx_alloc
# %bb.0:
	tail	malloc
.Lfunc_end0:
	.size	__rx_alloc, .Lfunc_end0-__rx_alloc
                                        # -- End function
	.globl	rx_vec_push                     # -- Begin function rx_vec_push
	.p2align	2
	.type	rx_vec_push,@function
rx_vec_push:                            # @rx_vec_push
# %bb.0:
	addi	sp, sp, -32
	sw	ra, 28(sp)                      # 4-byte Folded Spill
	sw	s0, 24(sp)                      # 4-byte Folded Spill
	sw	s1, 20(sp)                      # 4-byte Folded Spill
	sw	s2, 16(sp)                      # 4-byte Folded Spill
	sw	s3, 12(sp)                      # 4-byte Folded Spill
	sw	s4, 8(sp)                       # 4-byte Folded Spill
	addi	s1, a2, 0
	addi	s0, a0, 0
	lw	a0, 4(a0)
	lw	a2, 8(s0)
	bne	a0, a2, .LBB1_3
# %bb.1:
	addi	s2, a4, 0
	addi	s4, a1, 0
	mul	a0, a4, s1
	call	malloc
	lw	a1, 4(s0)
	addi	s3, a0, 0
	beq	a1, zero, .LBB1_4
# %bb.2:
	lw	a0, 8(s0)
	lw	a1, 0(s0)
	mul	a2, a0, s1
	addi	a0, s3, 0
	call	memcpy
	lw	a0, 4(s0)
	jal	zero, .LBB1_5
.LBB1_3:
	lw	s3, 0(s0)
	jal	zero, .LBB1_6
.LBB1_4:
	addi	a0, zero, 0
.LBB1_5:
	sw	s3, 0(s0)
	sw	s2, 8(s0)
	addi	a1, s4, 0
.LBB1_6:
	mul	a0, a0, s1
	add	a0, s3, a0
	addi	a2, s1, 0
	call	memcpy
	lw	a0, 4(s0)
	addi	a0, a0, 1
	sw	a0, 4(s0)
	lw	ra, 28(sp)                      # 4-byte Folded Reload
	lw	s0, 24(sp)                      # 4-byte Folded Reload
	lw	s1, 20(sp)                      # 4-byte Folded Reload
	lw	s2, 16(sp)                      # 4-byte Folded Reload
	lw	s3, 12(sp)                      # 4-byte Folded Reload
	lw	s4, 8(sp)                       # 4-byte Folded Reload
	addi	sp, sp, 32
	jalr	zero, 0(ra)
.Lfunc_end1:
	.size	rx_vec_push, .Lfunc_end1-rx_vec_push
                                        # -- End function
	.globl	rx_vec_remove                   # -- Begin function rx_vec_remove
	.p2align	2
	.type	rx_vec_remove,@function
rx_vec_remove:                          # @rx_vec_remove
# %bb.0:
	addi	sp, sp, -32
	sw	ra, 28(sp)                      # 4-byte Folded Spill
	sw	s0, 24(sp)                      # 4-byte Folded Spill
	sw	s1, 20(sp)                      # 4-byte Folded Spill
	sw	s2, 16(sp)                      # 4-byte Folded Spill
	sw	s3, 12(sp)                      # 4-byte Folded Spill
	addi	s1, a3, 0
	addi	s0, a0, 0
	lw	s2, 0(a0)
	addi	s3, a1, 0
	mul	a0, a3, a1
	add	s2, s2, a0
	addi	a0, a2, 0
	addi	a1, s2, 0
	addi	a2, a3, 0
	call	memcpy
	lw	a0, 4(s0)
	xori	a2, s3, -1
	add	a2, a0, a2
	beq	a2, zero, .LBB2_2
# %bb.1:
	add	a1, s2, s1
	mul	a2, a2, s1
	addi	a0, s2, 0
	call	memmove
	lw	a0, 4(s0)
.LBB2_2:
	addi	a0, a0, -1
	sw	a0, 4(s0)
	lw	ra, 28(sp)                      # 4-byte Folded Reload
	lw	s0, 24(sp)                      # 4-byte Folded Reload
	lw	s1, 20(sp)                      # 4-byte Folded Reload
	lw	s2, 16(sp)                      # 4-byte Folded Reload
	lw	s3, 12(sp)                      # 4-byte Folded Reload
	addi	sp, sp, 32
	jalr	zero, 0(ra)
.Lfunc_end2:
	.size	rx_vec_remove, .Lfunc_end2-rx_vec_remove
                                        # -- End function
	.globl	get_i32                         # -- Begin function get_i32
	.p2align	2
	.type	get_i32,@function
get_i32:                                # @get_i32
# %bb.0:
	addi	sp, sp, -16
	sw	ra, 12(sp)                      # 4-byte Folded Spill
	sw	zero, 8(sp)
	lui	a0, %hi(.L.str)
	addi	a0, a0, %lo(.L.str)
	addi	a1, sp, 8
	call	scanf
	lw	a0, 8(sp)
	lw	ra, 12(sp)                      # 4-byte Folded Reload
	addi	sp, sp, 16
	jalr	zero, 0(ra)
.Lfunc_end3:
	.size	get_i32, .Lfunc_end3-get_i32
                                        # -- End function
	.globl	print_i32                       # -- Begin function print_i32
	.p2align	2
	.type	print_i32,@function
print_i32:                              # @print_i32
# %bb.0:
	lui	a1, %hi(.L.str)
	addi	a1, a1, %lo(.L.str)
	addi	a2, a0, 0
	addi	a0, a1, 0
	addi	a1, a2, 0
	tail	printf
.Lfunc_end4:
	.size	print_i32, .Lfunc_end4-print_i32
                                        # -- End function
	.globl	println_i32                     # -- Begin function println_i32
	.p2align	2
	.type	println_i32,@function
println_i32:                            # @println_i32
# %bb.0:
	lui	a1, %hi(.L.str.1)
	addi	a1, a1, %lo(.L.str.1)
	addi	a2, a0, 0
	addi	a0, a1, 0
	addi	a1, a2, 0
	tail	printf
.Lfunc_end5:
	.size	println_i32, .Lfunc_end5-println_i32
                                        # -- End function
	.type	.L.str,@object                  # @.str
	.section	.rodata.str1.1,"aMS",@progbits,1
.L.str:
	.asciz	"%d"
	.size	.L.str, 3

	.type	.L.str.1,@object                # @.str.1
.L.str.1:
	.asciz	"%d\n"
	.size	.L.str.1, 4

	.ident	"Ubuntu clang version 22.1.8 (++20260714014902+ca7933e47d3a-1~exp1~20260714135019.80)"
	.section	".note.GNU-stack","",@progbits
	.addrsig
