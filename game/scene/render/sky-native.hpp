#pragma once
// GNU x86-64 System V. All symbols and scratch are private to the scene object.
// a_atlas/atlas.S sha256 39949e698b4e11ec44aecef3e83224057cc37a443e438eab5307f53a782ea43b
asm(R"PSKY(
 .pushsection .text
/* Perihelion 4096 x 4096 octahedral atlas. 16 binary32 lanes, System V AMD64.
 * See ABI.md. All public buffers may be unaligned and must be disjoint.
 * The copy-sign operation in wide/maps.hpp is sign-bit XOR.
 */
.intel_syntax noprefix
.section .rodata
.balign 64
.Lskyasm0_atlas_lanes:
    .float 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
.Lskyasm0_atlas_pair:
    .rept 4
    .byte 0,4,1,5,2,6,3,7,8,12,9,13,10,14,11,15
    .endr
.Lskyasm0_atlas_sign: .long 0x80000000
.Lskyasm0_atlas_abs:  .long 0x7fffffff
.Lskyasm0_atlas_one:  .float 1.0
.Lskyasm0_atlas_half: .float 0.5
.Lskyasm0_atlas_max:  .float 4095.0
.Lskyasm0_atlas_bound:.float 4094.0
.Lskyasm0_atlas_grid: .long 0x3a000801     /* float(2 / 4095) */
.Lskyasm0_atlas_norm: .long 0x3b808081     /* float(1 / 255) */
.Lskyasm0_atlas_byte: .long 255
.Lskyasm0_atlas_255:  .float 255.0
.Lskyasm0_atlas_ones: .long 0x01010101
.Lskyasm0_atlas_twos: .long 0x00020002

.text
/* Interpolate one unsigned byte channel. Preserve the order of the three
 * a + (b-a)*t evaluations and apply 1/255 only after the final mix.
 */
.macro atlas_channel offset, shift
    .if \shift
    vpsrld zmm10,zmm0,\shift
    vpsrld zmm11,zmm1,\shift
    vpsrld zmm12,zmm2,\shift
    vpsrld zmm13,zmm3,\shift
    .if \shift < 24
    vpandd zmm10,zmm10,zmm24
    vpandd zmm11,zmm11,zmm24
    vpandd zmm12,zmm12,zmm24
    vpandd zmm13,zmm13,zmm24
    .endif
    .else
    vpandd zmm10,zmm0,zmm24
    vpandd zmm11,zmm1,zmm24
    vpandd zmm12,zmm2,zmm24
    vpandd zmm13,zmm3,zmm24
    .endif
    vcvtdq2ps zmm10,zmm10
    vcvtdq2ps zmm11,zmm11
    vcvtdq2ps zmm12,zmm12
    vcvtdq2ps zmm13,zmm13
    vsubps zmm11,zmm11,zmm10
    vsubps zmm13,zmm13,zmm12
    vmulps zmm11,zmm11,zmm7
    vmulps zmm13,zmm13,zmm7
    vaddps zmm10,zmm10,zmm11
    vaddps zmm12,zmm12,zmm13
    vsubps zmm12,zmm12,zmm10
    vmulps zmm12,zmm12,zmm8
    vaddps zmm10,zmm10,zmm12
    vmulps zmm10,zmm10,zmm23
    vmovups [rsi+\offset],zmm10
.endm

.p2align 5
.local worker_peri_atlas16
.type worker_peri_atlas16,@function
worker_peri_atlas16:
    test rdx,rdx
    jz .Lskyasm0_atlas_done
    vbroadcastss zmm31,[rip+.Lskyasm0_atlas_one]
    vxorps xmm30,xmm30,xmm30
    vbroadcastss zmm29,[rip+.Lskyasm0_atlas_sign]
    vbroadcastss zmm28,[rip+.Lskyasm0_atlas_abs]
    vbroadcastss zmm27,[rip+.Lskyasm0_atlas_half]
    vbroadcastss zmm26,[rip+.Lskyasm0_atlas_max]
    vbroadcastss zmm25,[rip+.Lskyasm0_atlas_bound]
    vpbroadcastd zmm24,[rip+.Lskyasm0_atlas_byte]
    vbroadcastss zmm23,[rip+.Lskyasm0_atlas_norm]
    .p2align 5
.Lskyasm0_atlas_sample:
    vmovups zmm0,[rdi]
    vmovups zmm1,[rdi+64]
    vmovups zmm2,[rdi+128]
    vandps zmm3,zmm0,zmm28
    vandps zmm4,zmm1,zmm28
    vandps zmm5,zmm2,zmm28
    vaddps zmm3,zmm3,zmm4
    vaddps zmm3,zmm3,zmm5
    vdivps zmm3,zmm31,zmm3
    vcmpps k1,zmm2,zmm30,17
    vmulps zmm0,zmm0,zmm3
    vmulps zmm1,zmm1,zmm3
    vandps zmm3,zmm1,zmm28
    vandps zmm4,zmm0,zmm28
    vandps zmm5,zmm0,zmm29
    vandps zmm6,zmm1,zmm29
    vsubps zmm3,zmm31,zmm3
    vsubps zmm4,zmm31,zmm4
    vxorps zmm0{k1},zmm3,zmm5
    vxorps zmm1{k1},zmm4,zmm6
    vmulps zmm0,zmm0,zmm27
    vmulps zmm1,zmm1,zmm27
    vaddps zmm0,zmm27,zmm0
    vaddps zmm1,zmm27,zmm1
    vmaxps zmm0,zmm0,zmm30
    vmaxps zmm1,zmm1,zmm30
    vminps zmm0,zmm0,zmm31
    vminps zmm1,zmm1,zmm31
    vmulps zmm0,zmm0,zmm26
    vmulps zmm1,zmm1,zmm26
    vminps zmm2,zmm0,zmm25
    vminps zmm3,zmm1,zmm25
    vcvttps2dq zmm2,zmm2
    vcvttps2dq zmm3,zmm3
    vcvtdq2ps zmm4,zmm2
    vcvtdq2ps zmm5,zmm3
    vpslld zmm3,zmm3,12
    vpaddd zmm6,zmm2,zmm3
    vsubps zmm7,zmm0,zmm4
    vsubps zmm8,zmm1,zmm5
    kxnorw k1,k1,k1
    kxnorw k2,k2,k2
    kxnorw k3,k3,k3
    kxnorw k4,k4,k4
    vpgatherdd zmm0{k1},[rcx+zmm6*4]
    vpgatherdd zmm1{k2},[rcx+zmm6*4+4]
    vpgatherdd zmm2{k3},[rcx+zmm6*4+16384]
    vpgatherdd zmm3{k4},[rcx+zmm6*4+16388]
    atlas_channel 0,0
    atlas_channel 64,8
    atlas_channel 128,16
    atlas_channel 192,24
    add rdi,192
    add rsi,256
    dec rdx
    jnz .Lskyasm0_atlas_sample
    vzeroupper
.Lskyasm0_atlas_done:
    ret
.size worker_peri_atlas16,.-worker_peri_atlas16
.purgem atlas_channel

.p2align 5
.local worker_peri_atlas_direction16
.type worker_peri_atlas_direction16,@function
worker_peri_atlas_direction16:
.Lskyasm0_atlas_direction:
    test rdx,rdx
    jz .Lskyasm0_atlas_direction_done
    vbroadcastss zmm31,[rip+.Lskyasm0_atlas_one]
    vxorps xmm30,xmm30,xmm30
    vbroadcastss zmm29,[rip+.Lskyasm0_atlas_sign]
    vbroadcastss zmm28,[rip+.Lskyasm0_atlas_abs]
    vbroadcastss zmm27,[rip+.Lskyasm0_atlas_grid]
    vmovaps zmm26,[rip+.Lskyasm0_atlas_lanes]
    .p2align 5
.Lskyasm0_atlas_direction_loop:
    vpbroadcastd zmm0,[rdi]
    vpbroadcastd zmm1,[rdi+4]
    vcvtdq2ps zmm0,zmm0
    vcvtdq2ps zmm1,zmm1
    vaddps zmm0,zmm26,zmm0
    vmulps zmm0,zmm0,zmm27
    vmulps zmm1,zmm1,zmm27
    vsubps zmm0,zmm0,zmm31
    vsubps zmm1,zmm1,zmm31
    vandps zmm2,zmm0,zmm28
    vandps zmm3,zmm1,zmm28
    vsubps zmm2,zmm31,zmm2
    vsubps zmm2,zmm2,zmm3
    vxorps zmm3,zmm2,zmm29
    vmaxps zmm3,zmm3,zmm30
    vandps zmm4,zmm0,zmm29
    vandps zmm5,zmm1,zmm29
    vxorps zmm4,zmm4,zmm3
    vxorps zmm5,zmm5,zmm3
    vsubps zmm0,zmm0,zmm4
    vsubps zmm1,zmm1,zmm5
    vmulps zmm6,zmm0,zmm0
    vmulps zmm7,zmm1,zmm1
    vmulps zmm8,zmm2,zmm2
    vaddps zmm6,zmm6,zmm7
    vaddps zmm6,zmm6,zmm8
    vmaxps zmm6,zmm6,zmm30
    vsqrtps zmm6,zmm6
    vdivps zmm6,zmm31,zmm6
    vmulps zmm0,zmm0,zmm6
    vmulps zmm1,zmm1,zmm6
    vmulps zmm2,zmm2,zmm6
    vmovups [rsi],zmm0
    vmovups [rsi+64],zmm1
    vmovups [rsi+128],zmm2
    add rdi,8
    add rsi,192
    dec rdx
    jnz .Lskyasm0_atlas_direction_loop
    vzeroupper
.Lskyasm0_atlas_direction_done:
    ret
.size worker_peri_atlas_direction16,.-worker_peri_atlas_direction16

.p2align 5
.local worker_peri_atlas_pack16
.type worker_peri_atlas_pack16,@function
worker_peri_atlas_pack16:
.Lskyasm0_atlas_pack:
    test rdx,rdx
    jz .Lskyasm0_atlas_pack_done
    vbroadcastss zmm5,[rip+.Lskyasm0_atlas_one]
    vbroadcastss zmm6,[rip+.Lskyasm0_atlas_255]
    vxorps xmm4,xmm4,xmm4
    .p2align 5
.Lskyasm0_atlas_pack_loop:
    vmovups zmm0,[rdi]
    vmovups zmm1,[rdi+64]
    vmovups zmm2,[rdi+128]
    vmovups zmm3,[rdi+192]
    vmaxps zmm0,zmm0,zmm4
    vmaxps zmm1,zmm1,zmm4
    vmaxps zmm2,zmm2,zmm4
    vmaxps zmm3,zmm3,zmm4
    vminps zmm0,zmm0,zmm5
    vminps zmm1,zmm1,zmm5
    vminps zmm2,zmm2,zmm5
    vminps zmm3,zmm3,zmm5
    vmulps zmm0,zmm0,zmm6
    vmulps zmm1,zmm1,zmm6
    vmulps zmm2,zmm2,zmm6
    vmulps zmm3,zmm3,zmm6
    vcvtps2dq zmm0,zmm0
    vcvtps2dq zmm1,zmm1
    vcvtps2dq zmm2,zmm2
    vcvtps2dq zmm3,zmm3
    vpslld zmm1,zmm1,8
    vpslld zmm2,zmm2,16
    vpslld zmm3,zmm3,24
    vpord zmm0,zmm0,zmm1
    vpord zmm2,zmm2,zmm3
    vpord zmm0,zmm0,zmm2
    vmovdqu32 [rsi],zmm0
    add rdi,256
    add rsi,64
    dec rdx
    jnz .Lskyasm0_atlas_pack_loop
    vzeroupper
.Lskyasm0_atlas_pack_done:
    ret
.size worker_peri_atlas_pack16,.-worker_peri_atlas_pack16

/* Eight output texels per iteration. Rearrange horizontal neighbors by
 * channel, sum their bytes into words (maximum 510), then add both rows.
 */
.p2align 5
.local worker_peri_atlas_downsample16
.type worker_peri_atlas_downsample16,@function
worker_peri_atlas_downsample16:
    vmovdqa64 zmm5,[rip+.Lskyasm0_atlas_pair]
    vpbroadcastd zmm6,[rip+.Lskyasm0_atlas_ones]
    vpbroadcastd zmm7,[rip+.Lskyasm0_atlas_twos]
    mov eax,2048
.Lskyasm0_atlas_down_row:
    mov edx,256
    .p2align 5
.Lskyasm0_atlas_down_group:
    vmovdqu64 zmm0,[rdi]
    vmovdqu64 zmm1,[rdi+16384]
    vpshufb zmm0,zmm0,zmm5
    vpshufb zmm1,zmm1,zmm5
    vpmaddubsw zmm0,zmm0,zmm6
    vpmaddubsw zmm1,zmm1,zmm6
    vpaddw zmm0,zmm0,zmm1
    vpaddw zmm0,zmm0,zmm7
    vpsrlw zmm0,zmm0,2
    vpmovwb [rsi],zmm0
    add rdi,64
    add rsi,32
    dec edx
    jnz .Lskyasm0_atlas_down_group
    add rdi,16384
    dec eax
    jnz .Lskyasm0_atlas_down_row
    vzeroupper
    ret
.size worker_peri_atlas_downsample16,.-worker_peri_atlas_downsample16

/* Initialize full rows using batches of sixteen packets. A 64-byte-aligned
 * stack holds 128 bytes of coordinates, 3072 of rays, 4096 of materials.
 * The shader callback obeys the worker_peri_galaxy16 ABI and is never substituted.
 */
.p2align 5
.local worker_peri_atlas_init16
.type worker_peri_atlas_init16,@function
worker_peri_atlas_init16:
    test rdx,rdx
    jz .Lskyasm0_atlas_init_empty
    cmp rsi,4096
    jae .Lskyasm0_atlas_init_empty
    mov eax,4096
    sub eax,esi
    cmp rdx,rax
    ja .Lskyasm0_atlas_init_empty
    push rbp
    mov rbp,rsp
    push rbx
    push r12
    push r13
    push r14
    push r15
    and rsp,-64
    sub rsp,7296
    mov r12,rsi
    shl r12,14
    add r12,rdi
    mov r13d,esi
    lea r14d,[rsi+rdx]
    mov r15,rcx
.Lskyasm0_atlas_init_row:
    xor ebx,ebx
.Lskyasm0_atlas_init_batch:
    xor eax,eax
    mov ecx,ebx
.Lskyasm0_atlas_init_xy:
    mov [rsp+rax*8],ecx
    mov [rsp+rax*8+4],r13d
    add ecx,16
    inc eax
    cmp eax,16
    jb .Lskyasm0_atlas_init_xy
    mov rdi,rsp
    lea rsi,[rsp+128]
    mov edx,16
    call .Lskyasm0_atlas_direction
    lea rdi,[rsp+128]
    lea rsi,[rsp+3200]
    mov edx,16
    xor ecx,ecx
    call r15
    lea rdi,[rsp+3200]
    mov rsi,r12
    mov edx,16
    call .Lskyasm0_atlas_pack
    add r12,1024
    add ebx,256
    cmp ebx,4096
    jb .Lskyasm0_atlas_init_batch
    inc r13d
    cmp r13d,r14d
    jb .Lskyasm0_atlas_init_row
    lea rsp,[rbp-40]
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbx
    pop rbp
    vzeroupper
.Lskyasm0_atlas_init_empty:
    ret
.size worker_peri_atlas_init16,.-worker_peri_atlas_init16
.section .note.GNU-stack,"",@progbits

 .att_syntax prefix
 .popsection
)PSKY");
// a_stars/stars.S sha256 da165f7d46d29e109d2b00a6fa52425c9fdef0748a16665a7733fe0d87e9384a
asm(R"PSKY(
 .pushsection .text
.intel_syntax noprefix
.section .rodata
.balign 64
.Lskyasm1_lanes: .long 0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15
.Lskyasm1_compact: .long 0,1,2,4,5,6,8,9,10,12,13,14,0,0,0,0
.Lskyasm1_shuffle: .byte 0,1,2,4,5,6,8,9,10,12,13,14,-1,-1,-1,-1
.Lskyasm1_white: .float 255.0
.Lskyasm1_fourI: .long 4
.Lskyasm1_abs: .long 0x7fffffff
.Lskyasm1_one: .float 1.0
.Lskyasm1_two: .float 2.0
.Lskyasm1_three: .float 3.0
.Lskyasm1_four: .float 4.0
.Lskyasm1_b75: .float -4.0
.Lskyasm1_b70: .long 0xc0555555           # 1.f/(.7f-1.f)
.Lskyasm1_sixth: .long 0x3e2aaaab
.Lskyasm1_a2: .long 0x360d18ad            # .00145f*.00145f
.Lskyasm1_base: .long 0x3533a646          # a2/float(pi)
.Lskyasm1_core: .float 0.985
.Lskyasm1_wing: .float 0.015
.Lskyasm1_front: .float 0.00001
.Lskyasm1_limit: .float 245.0
.Lskyasm1_spread: .float 2.829
.Lskyasm1_cone: .float 1.46
.Lskyasm1_eps: .float 1.0e-8
.Lskyasm1_moff: .float 0.954929659

.text
# dot product with one packed detector axis. All products rounded independently.
.macro lensdot dst,x,y,z,offset
    vmulps \dst,\x,DWORD PTR [rcx+\offset]{1to16}
    vmulps zmm29,\y,DWORD PTR [rcx+\offset+4]{1to16}
    vmulps zmm30,\z,DWORD PTR [rcx+\offset+8]{1to16}
    vaddps \dst,\dst,zmm29
    vaddps \dst,\dst,zmm30
.endm

# ((2-|x|)_+^3 - 4 (1-|x|)_+^3)/6. Arguments do not overlap zmm26-28.
.macro aperture x
    vandps \x,\x,DWORD PTR [rip+.Lskyasm1_abs]{1to16}
    vbroadcastss zmm26,DWORD PTR [rip+.Lskyasm1_two]
    vsubps zmm26,zmm26,\x
    vsubps zmm27,zmm20,\x
    vmaxps zmm26,zmm21,zmm26
    vmaxps zmm27,zmm21,zmm27
    vmulps zmm28,zmm26,zmm26
    vmulps \x,zmm27,zmm27
    vmulps zmm26,zmm28,zmm26
    vmulps zmm27,\x,zmm27
    vmulps zmm27,zmm27,DWORD PTR [rip+.Lskyasm1_four]{1to16}
    vsubps \x,zmm26,zmm27
    vmulps \x,\x,DWORD PTR [rip+.Lskyasm1_sixth]{1to16}
.endm

# smooth(1,b,chord2 * inverse). zmm20=one, zmm21=zero.
.macro starfade dst,inverse,scale
    vmulps \dst,zmm9,\inverse
    vsubps \dst,\dst,zmm20
    vmulps \dst,\dst,DWORD PTR [rip+\scale]{1to16}
    vmaxps \dst,\dst,zmm21
    vminps \dst,\dst,zmm20
    vmulps zmm27,\dst,\dst
    vmulps zmm26,\dst,DWORD PTR [rip+.Lskyasm1_two]{1to16}
    vbroadcastss zmm28,DWORD PTR [rip+.Lskyasm1_three]
    vsubps zmm26,zmm28,zmm26
    vmulps \dst,zmm27,zmm26
.endm

.balign 32
.local worker_peri_starsrgb16
.type worker_peri_starsrgb16,@function
worker_peri_starsrgb16:
    mov eax,1
    jmp .Lskyasm1_entry
.size worker_peri_starsrgb16,.-worker_peri_starsrgb16
.local worker_peri_stars16
.type worker_peri_stars16,@function
worker_peri_stars16:
    xor eax,eax
.Lskyasm1_entry:
    test rdx,rdx
    jz .Lskyasm1_no_work
    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15
    push rax
    mov r8,[rcx]
    mov r9,[rcx+8]
    mov r10,[rcx+16]
    mov r12d,[rcx+24]
    mov r13d,[rcx+28]
    mov ebp,[rcx+32]
    shl ebp,4
    add ebp,r12d
    mov ebx,[rcx+36]
    vbroadcastss zmm20,DWORD PTR [rip+.Lskyasm1_one]
    vxorps xmm21,xmm21,xmm21
    vbroadcastss zmm22,DWORD PTR [rip+.Lskyasm1_a2]
    cmp ebx,1
    jne .Lskyasm1_packet
    vbroadcastss zmm31,DWORD PTR [rip+.Lskyasm1_spread]
    vdivps zmm31,zmm31,DWORD PTR [rcx+76]{1to16}
    vmovss xmm16,DWORD PTR [rcx+76]
    vucomiss xmm16,DWORD PTR [rip+.Lskyasm1_limit]
    ja .Lskyasm1_packet
    mov ebx,3                         # detector with radial core
.balign 16
.Lskyasm1_packet:
    # Keep packet data streaming over gaps in the sparse catalogue.
    cmp rdx,16
    jbe .Lskyasm1_requested
    prefetcht0 BYTE PTR [rdi+4096]
    prefetcht0 BYTE PTR [rdi+4160]
    prefetcht0 BYTE PTR [rdi+4224]
    prefetcht0 BYTE PTR [rdi+4288]
.Lskyasm1_requested:
    mov r14d,[r8]
    mov r15d,[r8+4]
    vxorps xmm3,xmm3,xmm3
    vxorps xmm4,xmm4,xmm4
    vxorps xmm5,xmm5,xmm5
    cmp r14d,r15d
    jae .Lskyasm1_store
    vmovups zmm0,[rdi]
    vmovups zmm1,[rdi+64]
    vmovups zmm2,[rdi+128]
    cmp ebx,2
    je .Lskyasm1_star
    cmp ebx,1
    jne .Lskyasm1_radial_init
    lensdot zmm17,zmm0,zmm1,zmm2,40
    vbroadcastss zmm16,DWORD PTR [rip+.Lskyasm1_front]
    vmaxps zmm17,zmm16,zmm17
    jmp .Lskyasm1_star
.Lskyasm1_radial_init:
    vbroadcastss zmm18,DWORD PTR [rip+.Lskyasm1_cone]
    vmulps zmm18,zmm18,[rdi+192]
    vmulps zmm18,zmm18,zmm18
    vaddps zmm18,zmm18,DWORD PTR [rip+.Lskyasm1_eps]{1to16}
    vdivps zmm18,zmm20,zmm18
    vmulps zmm19,zmm18,DWORD PTR [rip+.Lskyasm1_moff]{1to16}
.balign 16
.Lskyasm1_star:
    mov r11d,[r9+r14*4]
    cmp ebx,2
    je .Lskyasm1_plate_id
    imul r11,r11,48
    jmp .Lskyasm1_position
.Lskyasm1_plate_id:
    imul r11,r11,76
.Lskyasm1_position:
    add r11,r10
    vbroadcastss zmm23,DWORD PTR [r11]
    vbroadcastss zmm24,DWORD PTR [r11+4]
    vbroadcastss zmm25,DWORD PTR [r11+8]
    vsubps zmm6,zmm0,zmm23
    vsubps zmm7,zmm1,zmm24
    vsubps zmm8,zmm2,zmm25
    vmulps zmm9,zmm6,zmm6
    vmulps zmm14,zmm7,zmm7
    vmulps zmm15,zmm8,zmm8
    vaddps zmm9,zmm9,zmm14
    vaddps zmm9,zmm9,zmm15
    cmp ebx,2
    je .Lskyasm1_plate
    vbroadcastss zmm12,DWORD PTR [r11+44]
    vmovaps zmm10,zmm12
    test ebx,ebx
    jz .Lskyasm1_radius
    vmaxps zmm10,zmm31,zmm12
.Lskyasm1_radius:
    vmulps zmm10,zmm10,zmm10
    vcmpps k1,zmm9,zmm10,17
    kortestw k1,k1
    jz .Lskyasm1_next
    vmulps zmm12,zmm12,zmm12
    vdivps zmm12,zmm20,zmm12
    vmulps zmm13,zmm22,zmm12
    vaddps zmm13,zmm20,zmm13
    vmulps zmm13,zmm13,DWORD PTR [rip+.Lskyasm1_base]{1to16}
    add r11,32                        # Sample.energy
    cmp ebx,1
    jne .Lskyasm1_radial
    lensdot zmm14,zmm23,zmm24,zmm25,40
    vbroadcastss zmm15,DWORD PTR [rip+.Lskyasm1_front]
    vmaxps zmm14,zmm15,zmm14
    vbroadcastss zmm15,DWORD PTR [rcx+76]
    vdivps zmm15,zmm15,zmm14          # scale=focal/front
    lensdot zmm16,zmm6,zmm7,zmm8,40
    vdivps zmm16,zmm16,zmm17
    vmulps zmm23,zmm0,zmm16
    vmulps zmm24,zmm1,zmm16
    vmulps zmm25,zmm2,zmm16
    vsubps zmm6,zmm6,zmm23
    vsubps zmm7,zmm7,zmm24
    vsubps zmm8,zmm8,zmm25
    lensdot zmm11,zmm6,zmm7,zmm8,52
    lensdot zmm10,zmm6,zmm7,zmm8,64
    vmulps zmm11,zmm11,zmm15
    vmulps zmm10,zmm10,zmm15
    vmulps zmm15,zmm15,zmm15
    vdivps zmm15,zmm15,zmm14
    aperture zmm11
    aperture zmm10
    vmulps zmm11,zmm11,zmm10
    vmulps zmm11,zmm11,zmm15
    jmp .Lskyasm1_combine
.Lskyasm1_radial:
    vmulps zmm11,zmm9,zmm18
    vaddps zmm11,zmm20,zmm11
    vmulps zmm11,zmm11,zmm11
    vmulps zmm11,zmm11,zmm11
    vdivps zmm11,zmm19,zmm11
    vdivps zmm10,zmm20,zmm10
    starfade zmm14,zmm10,.Lskyasm1_b70
    vmulps zmm11,zmm11,zmm14
    jmp .Lskyasm1_combine
.Lskyasm1_plate:
    # The four-by-four support also counts when no lane is in the wing.
    mov eax,r13d
    sub eax,[r11+40]
    cmp eax,4
    jae .Lskyasm1_no_row
    vpbroadcastd zmm10,r12d
    vpsubd zmm10,zmm10,DWORD PTR [r11+36]{1to16}
    vpaddd zmm10,zmm10,[rip+.Lskyasm1_lanes]
    vpcmpud k1,zmm10,DWORD PTR [rip+.Lskyasm1_fourI]{1to16},1
    kortestw k1,k1
    jz .Lskyasm1_no_row
    vbroadcastf32x4 zmm11,[r11+44]
    vpermps zmm11{k1}{z},zmm10,zmm11
    vmulps zmm11,zmm11,DWORD PTR [r11+rax*4+60]{1to16}
    jmp .Lskyasm1_plate_wing
.Lskyasm1_no_row:
    vcmpps k1,zmm9,DWORD PTR [r11+24]{1to16},17
    kortestw k1,k1
    jz .Lskyasm1_next
    vxorps xmm11,xmm11,xmm11
.Lskyasm1_plate_wing:
    vbroadcastss zmm12,DWORD PTR [r11+28]
    vbroadcastss zmm13,DWORD PTR [r11+32]
    add r11,12                        # Response.energy
.Lskyasm1_combine:
    vaddps zmm15,zmm22,zmm9
    vmulps zmm15,zmm15,zmm15
    starfade zmm14,zmm12,.Lskyasm1_b75
    vmulps zmm14,zmm13,zmm14
    vdivps zmm14,zmm14,zmm15
    vmulps zmm11,zmm11,DWORD PTR [rip+.Lskyasm1_core]{1to16}
    vmulps zmm14,zmm14,DWORD PTR [rip+.Lskyasm1_wing]{1to16}
    vaddps zmm11,zmm11,zmm14
    vmulps zmm6,zmm11,DWORD PTR [r11]{1to16}
    vmulps zmm7,zmm11,DWORD PTR [r11+4]{1to16}
    vmulps zmm8,zmm11,DWORD PTR [r11+8]{1to16}
    vaddps zmm3,zmm3,zmm6
    vaddps zmm4,zmm4,zmm7
    vaddps zmm5,zmm5,zmm8
.Lskyasm1_next:
    inc r14d
    cmp r14d,r15d
    jb .Lskyasm1_star
.Lskyasm1_store:
    cmp DWORD PTR [rsp],0
    jne .Lskyasm1_pack
    vmovups [rsi],zmm3
    vmovups [rsi+64],zmm4
    vmovups [rsi+128],zmm5
    add rsi,192
.Lskyasm1_advance:
    add rdi,256
    add r8,4
    add r12d,16
    cmp r12d,ebp
    jne .Lskyasm1_continue
    mov r12d,[rcx+24]
    inc r13d
.Lskyasm1_continue:
    dec rdx
    jnz .Lskyasm1_packet
    add rsp,8
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
    vzeroupper
.Lskyasm1_no_work:
    ret
.Lskyasm1_pack:
    # packRGB: sat, scale, nearest even, remove alpha bytes and compact.
    vbroadcastss zmm6,DWORD PTR [rip+.Lskyasm1_white]
    .irp c,3,4,5
    vmaxps zmm\c,zmm\c,zmm21
    vminps zmm\c,zmm\c,zmm20
    vmulps zmm\c,zmm\c,zmm6
    vcvtps2dq zmm\c,zmm\c
    .endr
    vpslld zmm4,zmm4,8
    vpslld zmm5,zmm5,16
    vpord zmm3,zmm3,zmm4
    vpord zmm3,zmm3,zmm5
    vbroadcasti32x4 zmm6,[rip+.Lskyasm1_shuffle]
    vpshufb zmm3,zmm3,zmm6
    vmovdqa32 zmm6,[rip+.Lskyasm1_compact]
    vpermd zmm3,zmm6,zmm3
    vmovdqu [rsi],ymm3
    vextracti32x4 [rsi+32],zmm3,2
    add rsi,48
    jmp .Lskyasm1_advance
.size worker_peri_stars16,.-worker_peri_stars16
.section .rodata
.balign 64
.Lskyasm1_samples: .long 0,12,24,36,48,60,72,84,96,108,120,132,144,156,168,180
.Lskyasm1_spans: .long 0,5,10,15,20,25,30,35,40,45,50,55,60,65,70,75
.Lskyasm1_half: .float 0.5
.Lskyasm1_small: .float 0.001
.Lskyasm1_pad: .float 0.000004
.Lskyasm1_low: .float 256.0
.Lskyasm1_high: .float 500000.0
.Lskyasm1_front64: .double 0.00001
.Lskyasm1_half64: .double 0.5
.Lskyasm1_one64: .double 1.0
.Lskyasm1_three64: .double 3.0
.Lskyasm1_four64: .double 4.0
.Lskyasm1_six64: .double 6.0
.Lskyasm1_abs64: .quad 0x7fffffffffffffff
.text
# Projection structure. H,Vt,W are three triples of doubles, followed by
# determinant, plate focal, six signed bounds, camera focal.
# Endpoint distance, double precision, explicit order of the three squares.
.macro endpoint offset,slope,out
    vcvtss2sd xmm0,\slope,\slope
    vmulsd xmm1,xmm0,[rcx+48]
    vmulsd xmm2,xmm0,[rcx+56]
    vmulsd xmm3,xmm0,[rcx+64]
    vmovsd xmm4,[rcx+\offset]
    vmovsd xmm5,[rcx+\offset+8]
    vmovsd xmm6,[rcx+\offset+16]
    vsubsd xmm1,xmm4,xmm1
    vsubsd xmm2,xmm5,xmm2
    vsubsd xmm3,xmm6,xmm3
    vmulsd xmm1,xmm1,xmm1
    vmulsd xmm2,xmm2,xmm2
    vmulsd xmm3,xmm3,xmm3
    vaddsd xmm1,xmm1,xmm2
    vaddsd xmm1,xmm1,xmm3
    vsqrtsd \out,xmm1,xmm1
.endm
.macro axis off,v
    vcvtsd2ss xmm0,xmm0,QWORD PTR [rcx+\off]
    vbroadcastss zmm\v,xmm0
.endm
.macro projdot d,a,b,c
    vmulps zmm\d,zmm0,zmm\a
    vmulps zmm13,zmm1,zmm\b
    vmulps zmm14,zmm2,zmm\c
    vaddps zmm\d,zmm\d,zmm13
    vaddps zmm\d,zmm\d,zmm14
.endm
.macro gather field,d
    kmovw k1,k2
    vgatherdps zmm\d{k1},DWORD PTR [rdi+zmm30*4+\field]
.endm
.macro scatter field,s
    vpcompressd zmm15{k2}{z},zmm\s
    kmovw k1,edx
    vpscatterdd DWORD PTR [rsi+zmm31*4+\field]{k1},zmm15
.endm

# size_t worker_peri_starspans16(const Sample *, Span *, size_t stars, const Projection *);
# Visit catalogue order directly, preserving the exact per-source tests.
# Return SIZE_MAX if the crop or camera focal is outside raster bounds.
.balign 32
.local worker_peri_starspanssoa16
.type worker_peri_starspanssoa16,@function
worker_peri_starspanssoa16:
    mov DWORD PTR [rsp-28],1
    jmp .Lskyasm1_span_shared
.size worker_peri_starspanssoa16,.-worker_peri_starspanssoa16
.local worker_peri_starspans16
.type worker_peri_starspans16,@function
worker_peri_starspans16:
    mov DWORD PTR [rsp-28],0
.Lskyasm1_span_shared:
    mov eax,[rcx+88]
    mov r8d,[rcx+92]
    mov r9d,[rcx+96]
    mov r10d,[rcx+100]
    mov r11d,eax
    or r11d,r8d
    test r11d,15
    jnz .Lskyasm1_span_invalid
    test eax,eax
    js .Lskyasm1_span_invalid
    test r9d,r9d
    js .Lskyasm1_span_invalid
    cmp r8d,eax
    jle .Lskyasm1_span_invalid
    cmp r10d,r9d
    jle .Lskyasm1_span_invalid
    cmp r8d,[rcx+104]
    jg .Lskyasm1_span_invalid
    cmp r10d,[rcx+108]
    jg .Lskyasm1_span_invalid
    cmp DWORD PTR [rcx+104],4096
    jg .Lskyasm1_span_invalid
    cmp DWORD PTR [rcx+108],4096
    jg .Lskyasm1_span_invalid
    vbroadcastss zmm29,DWORD PTR [rcx+112]
    vucomiss xmm29,[rip+.Lskyasm1_low]
    jb .Lskyasm1_span_invalid
    vucomiss xmm29,[rip+.Lskyasm1_high]
    jae .Lskyasm1_span_invalid
    vmovss xmm0,[rip+.Lskyasm1_half]
    vcvtsi2ss xmm1,xmm0,DWORD PTR [rcx+104]
    vcvtsi2ss xmm2,xmm0,DWORD PTR [rcx+108]
    vmulss xmm1,xmm1,xmm0
    vmulss xmm2,xmm2,xmm0
    vbroadcastss zmm27,xmm1                 # w/2
    vbroadcastss zmm28,xmm2                 # h/2
    vcvtsi2ss xmm3,xmm0,eax
    vcvtsi2ss xmm4,xmm0,r8d
    vcvtsi2ss xmm5,xmm0,r10d
    vcvtsi2ss xmm6,xmm0,r9d
    vsubss xmm3,xmm3,xmm1
    vsubss xmm4,xmm4,xmm1
    vsubss xmm5,xmm2,xmm5
    vsubss xmm6,xmm2,xmm6
    vdivss xmm16,xmm3,xmm29
    vdivss xmm17,xmm4,xmm29
    vdivss xmm18,xmm5,xmm29
    vdivss xmm19,xmm6,xmm29
    endpoint 0,xmm16,xmm7
    endpoint 0,xmm17,xmm8
    vmaxsd xmm7,xmm7,xmm8
    vcvtsd2ss xmm7,xmm7,xmm7
    vbroadcastss zmm20,xmm7
    endpoint 24,xmm18,xmm7
    endpoint 24,xmm19,xmm8
    vmaxsd xmm7,xmm7,xmm8
    vcvtsd2ss xmm7,xmm7,xmm7
    vbroadcastss zmm21,xmm7
    vbroadcastss zmm16,xmm16
    vbroadcastss zmm17,xmm17
    vbroadcastss zmm18,xmm18
    vbroadcastss zmm19,xmm19
    vbroadcastss zmm22,DWORD PTR [rip+.Lskyasm1_spread]
    vdivps zmm22,zmm22,zmm29
    dec r8d
    dec r10d
    vpbroadcastd zmm23,eax
    vpbroadcastd zmm24,r8d
    vpbroadcastd zmm25,r9d
    vpbroadcastd zmm26,r10d
    vmovdqa32 zmm30,[rip+.Lskyasm1_samples]
    vmovdqa32 zmm31,[rip+.Lskyasm1_spans]
    vmovdqa32 zmm5,[rip+.Lskyasm1_lanes]
    axis 0,6
    axis 8,7
    axis 16,8
    axis 24,9
    axis 32,10
    axis 40,11
    # W can be kept as floats in the red zone for three broadcasts.
    .irp j,0,1,2
    vcvtsd2ss xmm0,xmm0,QWORD PTR [rcx+48+8*\j]
    vmovss DWORD PTR [rsp-24+4*\j],xmm0
    .endr
    mov r8,rdx
    xor eax,eax
    xor r9d,r9d
    test r8,r8
    jz .Lskyasm1_span_end
.balign 16
.Lskyasm1_span_group:
    # Masked tail gathers must never touch a non-existent Sample.
    vpbroadcastd zmm15,r8d
    vpcmpud k2,zmm5,zmm15,1
    cmp DWORD PTR [rsp-28],0
    jnz .Lskyasm1_soa_read
    gather 0,0
    gather 4,1
    gather 8,2
    gather 44,3
    add rdi,768
    jmp .Lskyasm1_span_test
.Lskyasm1_soa_read:
    vmovups zmm0,[rdi]
    vmovups zmm1,[rdi+64]
    vmovups zmm2,[rdi+128]
    vmovups zmm3,[rdi+192]
    add rdi,256
.Lskyasm1_span_test:
    vmulps zmm4,zmm0,DWORD PTR [rsp-24]{1to16}
    vmulps zmm13,zmm1,DWORD PTR [rsp-20]{1to16}
    vmulps zmm14,zmm2,DWORD PTR [rsp-16]{1to16}
    vaddps zmm4,zmm4,zmm13
    vaddps zmm4,zmm4,zmm14                # sz
    vmaxps zmm3,zmm22,zmm3
    vaddps zmm3,zmm3,DWORD PTR [rip+.Lskyasm1_pad]{1to16}
    vxorps xmm15,xmm15,xmm15
    vcmpps k2{k2},zmm15,zmm4,17
    kortestw k2,k2
    jz .Lskyasm1_span_next
    projdot 12,9,10,11                     # sy
    vmulps zmm15,zmm3,zmm21
    vaddps zmm13,zmm12,zmm15
    vsubps zmm12,zmm12,zmm15
    vmulps zmm14,zmm4,zmm18
    vcmpps k2{k2},zmm14,zmm13,17
    vmulps zmm14,zmm4,zmm19
    vcmpps k2{k2},zmm12,zmm14,17
    kortestw k2,k2
    jz .Lskyasm1_span_next
    vmovaps zmm15,zmm13                     # sy+padY
    vmulps zmm0,zmm0,zmm6
    vmulps zmm1,zmm1,zmm7
    vmulps zmm2,zmm2,zmm8
    vaddps zmm13,zmm0,zmm1
    vaddps zmm13,zmm13,zmm2                # sx
    vmulps zmm3,zmm3,zmm20
    vsubps zmm0,zmm13,zmm3
    vaddps zmm1,zmm13,zmm3
    vmulps zmm14,zmm4,zmm16
    vcmpps k2{k2},zmm14,zmm1,17
    vmulps zmm14,zmm4,zmm17
    vcmpps k2{k2},zmm0,zmm14,17
    kortestw k2,k2
    jz .Lskyasm1_span_next
    vbroadcastss zmm3,DWORD PTR [rip+.Lskyasm1_small]
    vmaxps zmm4,zmm3,zmm4
    vdivps zmm4,zmm29,zmm4
    vmulps zmm0,zmm0,zmm4
    vmulps zmm1,zmm1,zmm4
    vmulps zmm2,zmm15,zmm4
    vmulps zmm3,zmm12,zmm4
    vaddps zmm0,zmm27,zmm0
    vaddps zmm1,zmm27,zmm1
    vsubps zmm2,zmm28,zmm2
    vsubps zmm3,zmm28,zmm3
    vcvttps2dq zmm0,zmm0
    vcvttps2dq zmm1,zmm1
    vcvttps2dq zmm2,zmm2
    vcvttps2dq zmm3,zmm3
    vpmaxsd zmm0,zmm0,zmm23
    vpminsd zmm1,zmm1,zmm24
    vpmaxsd zmm2,zmm2,zmm25
    vpminsd zmm3,zmm3,zmm26
    vpcmpd k2{k2},zmm0,zmm1,2
    vpcmpd k2{k2},zmm2,zmm3,2
    kortestw k2,k2
    jz .Lskyasm1_span_next
    vpsubd zmm0,zmm0,zmm23
    vpsubd zmm1,zmm1,zmm23
    vpsrld zmm0,zmm0,4
    vpsrld zmm1,zmm1,4
    vpsubd zmm2,zmm2,zmm25
    vpsubd zmm3,zmm3,zmm25
    vpbroadcastd zmm4,r9d
    vpaddd zmm4,zmm4,zmm5
    kmovw edx,k2
    popcnt r10d,edx
    mov edx,1
    shlx edx,edx,r10d
    dec edx
    scatter 0,0
    scatter 4,1
    scatter 8,2
    scatter 12,3
    scatter 16,4
    add rax,r10
    imul r10,r10,20
    add rsi,r10
.Lskyasm1_span_next:
    add r9d,16
    sub r8,16
    ja .Lskyasm1_span_group
.Lskyasm1_span_end:
    vzeroupper
    ret
.Lskyasm1_span_invalid:
    mov rax,-1
    vzeroupper
    ret
.size worker_peri_starspans16,.-worker_peri_starspans16
.text
# size_t worker_peri_startiles16(const Span*, uint32_t* offsets, size_t count,
#                         const TileArgs*);
# TileArgs has packet stride, rows, mode, reserved, ids, scratch, capacity.
# Return the required number of IDs even for a count-only pass. No partial
# writes to ids or scratch when capacity is too small.
.balign 32
.local worker_peri_startiles16
.type worker_peri_startiles16,@function
worker_peri_startiles16:
    push rbx
    push rbp
    push r12
    push r13
    push r14
    push r15
    mov r8,rdi
    mov r9,rsi
    mov r10,rdx
    mov r11d,[rcx]
    mov r12,rcx
    mov r13d,[rcx+4]
    cmp r11d,256
    ja .Lskyasm1_tiles_fail
    cmp r13d,4096
    ja .Lskyasm1_tiles_fail
    imul r13d,r11d
    test r13d,r13d
    jz .Lskyasm1_tiles_fail
    lea ecx,[r13+1]
    xor eax,eax
    mov rdi,r9
    rep stosd
    mov rdi,r8
    mov rsi,r10
    test rsi,rsi
    jz .Lskyasm1_tiles_done
.Lskyasm1_count_span:
    mov edx,[rdi]
    mov ecx,[rdi+4]
    mov ebx,[rdi+8]
    mov ebp,[rdi+12]
    cmp edx,ecx
    ja .Lskyasm1_tiles_fail
    cmp ecx,r11d
    jae .Lskyasm1_tiles_fail
    cmp ebx,ebp
    ja .Lskyasm1_tiles_fail
    cmp ebp,[r12+4]
    jae .Lskyasm1_tiles_fail
    imul ebx,r11d
    imul ebp,r11d
.Lskyasm1_count_row:
    lea r14d,[rbx+rdx]
    lea r15d,[rbx+rcx]
.Lskyasm1_count_cell:
    add DWORD PTR [r9+r14*4+4],1
    jc .Lskyasm1_tiles_fail
    inc r14d
    cmp r14d,r15d
    jbe .Lskyasm1_count_cell
    add ebx,r11d
    cmp ebx,ebp
    jbe .Lskyasm1_count_row
    add rdi,20
    dec rsi
    jnz .Lskyasm1_count_span
    mov ecx,1
.Lskyasm1_prefix:
    add eax,[r9+rcx*4]
    jc .Lskyasm1_tiles_fail
    mov [r9+rcx*4],eax
    inc ecx
    cmp ecx,r13d
    jbe .Lskyasm1_prefix
    mov r14,[r12+16]
    mov r15,[r12+24]
    cmp rax,[r12+32]
    ja .Lskyasm1_tiles_done
    test r14,r14
    jz .Lskyasm1_tiles_done
    test r15,r15
    jz .Lskyasm1_tiles_done
    mov rsi,r9
    mov rdi,r15
    mov ecx,r13d
    rep movsd
    xor esi,esi
.Lskyasm1_write_span:
    mov ebx,[r8+8]
    mov ebp,[r8+12]
    imul ebx,r11d
    imul ebp,r11d
    mov edi,[r8+16]
    cmp DWORD PTR [r12+8],2
    cmove edi,esi
.Lskyasm1_write_row:
    mov edx,[r8]
    mov ecx,[r8+4]
    add edx,ebx
    add ecx,ebx
.Lskyasm1_write_cell:
    mov r9d,[r15+rdx*4]
    inc DWORD PTR [r15+rdx*4]
    mov [r14+r9*4],edi
    inc edx
    cmp edx,ecx
    jbe .Lskyasm1_write_cell
    add ebx,r11d
    cmp ebx,ebp
    jbe .Lskyasm1_write_row
    add r8,20
    inc rsi
    cmp rsi,r10
    jb .Lskyasm1_write_span
    jmp .Lskyasm1_tiles_done
.Lskyasm1_tiles_fail:
    mov rax,-1
.Lskyasm1_tiles_done:
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbp
    pop rbx
    ret
.size worker_peri_startiles16,.-worker_peri_startiles16

# Unit direction in xmm0..2, explicit double dot product.
.macro platedot dst,off
    vmulsd \dst,xmm0,[rcx+\off]
    vmulsd xmm6,xmm1,[rcx+\off+8]
    vmulsd xmm7,xmm2,[rcx+\off+16]
    vaddsd \dst,\dst,xmm6
    vaddsd \dst,\dst,xmm7
.endm
# Cubic cardinal response around floor(centre). Arguments in xmm5.
.macro weights origin,field
    vroundsd xmm6,xmm5,xmm5,1
    vcvttsd2si eax,xmm6
    dec eax
    mov [rsi+\origin],eax
    vsubsd xmm5,xmm5,xmm6            # t
    vsubsd xmm6,xmm11,xmm5          # u
    vmulsd xmm7,xmm5,xmm5
    vmulsd xmm8,xmm6,xmm6
    vmulsd xmm9,xmm5,xmm12
    vmulsd xmm10,xmm6,xmm12
    vsubsd xmm9,xmm9,xmm14
    vsubsd xmm10,xmm10,xmm14
    vmulsd xmm9,xmm7,xmm9
    vmulsd xmm10,xmm8,xmm10
    vmulsd xmm7,xmm7,xmm5
    vmulsd xmm8,xmm8,xmm6
    vaddsd xmm9,xmm13,xmm9
    vaddsd xmm10,xmm13,xmm10
    vunpcklpd xmm8,xmm8,xmm9
    vunpcklpd xmm10,xmm10,xmm7
    vinsertf128 ymm8,ymm8,xmm10,1
    vdivpd ymm8,ymm8,ymm14
    vcvtpd2ps xmm8,ymm8
    vmovups [rsi+\field],xmm8
.endm
# void worker_peri_starresponse16(const Sample* catalogue, Response* out,
#                           size_t n, const Projection* p, const Span* spans)
.balign 32
.local worker_peri_starresponse16
.type worker_peri_starresponse16,@function
worker_peri_starresponse16:
    test rdx,rdx
    jz .Lskyasm1_response_end
    vmovsd xmm11,[rip+.Lskyasm1_one64]
    vmovsd xmm12,[rip+.Lskyasm1_three64]
    vmovsd xmm13,[rip+.Lskyasm1_four64]
    vbroadcastsd ymm14,[rip+.Lskyasm1_six64]
    vcvtsd2ss xmm15,xmm15,[rcx+80]
    vmovss xmm0,[rip+.Lskyasm1_spread]
    vdivss xmm15,xmm0,xmm15
    mov eax,[rcx+104]
    dec eax
    vcvtsi2sd xmm16,xmm0,eax
    vmulsd xmm16,xmm16,[rip+.Lskyasm1_half64]
    mov eax,[rcx+108]
    dec eax
    vcvtsi2sd xmm17,xmm0,eax
    vmulsd xmm17,xmm17,[rip+.Lskyasm1_half64]
    vmovq xmm18,QWORD PTR [rcx+72]
    vmovq xmm19,QWORD PTR [rip+.Lskyasm1_abs64]
    vandpd xmm18,xmm18,xmm19
.balign 16
.Lskyasm1_response:
    mov eax,[r8+16]
    imul rax,rax,48
    lea r9,[rdi+rax]
    mov rax,[r9]
    mov [rsi],rax
    mov eax,[r9+8]
    mov [rsi+8],eax
    mov rax,[r9+32]
    mov [rsi+12],rax
    mov eax,[r9+40]
    mov [rsi+20],eax
    vmovss xmm0,[r9+44]
    vmaxss xmm1,xmm15,xmm0
    vmulss xmm1,xmm1,xmm1
    vmovss [rsi+24],xmm1
    vmulss xmm0,xmm0,xmm0
    vmovss xmm1,[rip+.Lskyasm1_one]
    vdivss xmm0,xmm1,xmm0
    vmovss [rsi+28],xmm0
    vmulss xmm0,xmm0,[rip+.Lskyasm1_a2]
    vaddss xmm0,xmm1,xmm0
    vmulss xmm0,xmm0,[rip+.Lskyasm1_base]
    vmovss [rsi+32],xmm0
    vcvtss2sd xmm0,xmm0,[r9]
    vcvtss2sd xmm1,xmm1,[r9+4]
    vcvtss2sd xmm2,xmm2,[r9+8]
    vmulsd xmm3,xmm0,xmm0
    vmulsd xmm4,xmm1,xmm1
    vmulsd xmm5,xmm2,xmm2
    vaddsd xmm3,xmm3,xmm4
    vaddsd xmm3,xmm3,xmm5
    vsqrtsd xmm3,xmm3,xmm3
    vdivsd xmm3,xmm11,xmm3
    vmulsd xmm0,xmm0,xmm3
    vmulsd xmm1,xmm1,xmm3
    vmulsd xmm2,xmm2,xmm3
    platedot xmm3,48
    vmovsd xmm4,[rip+.Lskyasm1_front64]
    vmaxsd xmm3,xmm4,xmm3
    vmovsd xmm4,[rcx+80]
    vdivsd xmm4,xmm4,xmm3
    platedot xmm5,0
    vmulsd xmm5,xmm4,xmm5
    vaddsd xmm5,xmm16,xmm5
    weights 36,44
    platedot xmm5,24
    vmulsd xmm5,xmm4,xmm5
    vsubsd xmm5,xmm17,xmm5
    weights 40,60
    vmulsd xmm4,xmm4,xmm4
    vmulsd xmm3,xmm18,xmm3
    vdivsd xmm4,xmm4,xmm3
    vcvtsd2ss xmm4,xmm4,xmm4
    vbroadcastss xmm4,xmm4
    vmulps xmm8,xmm8,xmm4
    vmovups [rsi+60],xmm8
    add r8,20
    add rsi,76
    dec rdx
    jnz .Lskyasm1_response
    vzeroupper
.Lskyasm1_response_end:
    ret
.size worker_peri_starresponse16,.-worker_peri_starresponse16
.text
# Build the immutable 16-sample projection groups once per catalogue.
# void worker_peri_starpack16(const Sample*, float* groups, size_t count)
.balign 32
.local worker_peri_starpack16
.type worker_peri_starpack16,@function
worker_peri_starpack16:
    test rdx,rdx
    jz .Lskyasm1_starpack_end
    vmovdqa32 zmm30,[rip+.Lskyasm1_samples]
    vmovdqa32 zmm5,[rip+.Lskyasm1_lanes]
.Lskyasm1_starpack:
    vpbroadcastd zmm15,edx
    vpcmpud k2,zmm5,zmm15,1
    vxorps xmm0,xmm0,xmm0
    vxorps xmm1,xmm1,xmm1
    vxorps xmm2,xmm2,xmm2
    vxorps xmm3,xmm3,xmm3
    gather 0,0
    gather 4,1
    gather 8,2
    gather 44,3
    vmovups [rsi],zmm0
    vmovups [rsi+64],zmm1
    vmovups [rsi+128],zmm2
    vmovups [rsi+192],zmm3
    add rdi,768
    add rsi,256
    sub rdx,16
    ja .Lskyasm1_starpack
    vzeroupper
.Lskyasm1_starpack_end:
    ret
.size worker_peri_starpack16,.-worker_peri_starpack16

.section .rodata
.balign 8
.Lskyasm1_det_error: .double 0.001
.Lskyasm1_basis_max: .double 1.001
.text
.macro cross3 a,b
    vmovsd xmm0,[rdi+\a]
    vmovsd xmm1,[rdi+\a+8]
    vmovsd xmm2,[rdi+\a+16]
    vmulsd xmm3,xmm1,[rdi+\b+16]
    vmulsd xmm4,xmm2,[rdi+\b]
    vmulsd xmm5,xmm0,[rdi+\b+8]
    vmulsd xmm1,xmm1,[rdi+\b]
    vmulsd xmm2,xmm2,[rdi+\b+8]
    vmulsd xmm0,xmm0,[rdi+\b+16]
    vsubsd xmm3,xmm3,xmm2
    vsubsd xmm4,xmm4,xmm0
    vsubsd xmm5,xmm5,xmm1
.endm
.macro dual offset
    vmulsd xmm3,xmm3,xmm10
    vmulsd xmm4,xmm4,xmm10
    vmulsd xmm5,xmm5,xmm10
    vmovsd [rsi+\offset],xmm3
    vmovsd [rsi+\offset+8],xmm4
    vmovsd [rsi+\offset+16],xmm5
    vmulsd xmm3,xmm3,xmm3
    vmulsd xmm4,xmm4,xmm4
    vmulsd xmm5,xmm5,xmm5
    vaddsd xmm3,xmm3,xmm4
    vaddsd xmm3,xmm3,xmm5
    vsqrtsd xmm3,xmm3,xmm3
    vucomisd xmm3,QWORD PTR [rip+.Lskyasm1_basis_max]
    ja .Lskyasm1_dual_invalid
.endm
# int worker_peri_starprojection16(const Basis* basis, Projection* p)
# Basis is right, up, forward and exact focal in f64. The six bounds and
# camera focal follow. Return 0 on a singular or non-orthonormal detector.
.balign 32
.local worker_peri_starprojection16
.type worker_peri_starprojection16,@function
worker_peri_starprojection16:
    cross3 24,48
    vmulsd xmm6,xmm3,[rdi]
    vmulsd xmm7,xmm4,[rdi+8]
    vmulsd xmm8,xmm5,[rdi+16]
    vaddsd xmm6,xmm6,xmm7
    vaddsd xmm6,xmm6,xmm8
    vmovq xmm9,QWORD PTR [rip+.Lskyasm1_abs64]
    vandpd xmm7,xmm6,xmm9
    vmovsd xmm8,[rip+.Lskyasm1_one64]
    vsubsd xmm7,xmm7,xmm8
    vandpd xmm7,xmm7,xmm9
    vucomisd xmm7,QWORD PTR [rip+.Lskyasm1_det_error]
    jae .Lskyasm1_dual_invalid
    jp .Lskyasm1_dual_invalid
    vmovsd [rsi+72],xmm6
    vdivsd xmm10,xmm8,xmm6
    dual 0
    cross3 48,0
    dual 24
    cross3 0,24
    dual 48
    vmovupd ymm0,[rdi+72]
    vmovupd [rsi+80],ymm0
    mov eax,[rdi+104]
    mov [rsi+112],eax
    mov eax,1
    vzeroupper
    ret
.Lskyasm1_dual_invalid:
    xor eax,eax
    vzeroupper
    ret
.size worker_peri_starprojection16,.-worker_peri_starprojection16
.section .rodata
.balign 4
.Lskyasm1_reach: .float 0.00825
.Lskyasm1_floorSupport: .float 0.0031
.Lskyasm1_halfside: .float 144.0
.Lskyasm1_side: .long 288
.Lskyasm1_maxbin: .long 287
.Lskyasm1_face: .long 82944
.Lskyasm1_i1: .long 1
.Lskyasm1_i8: .long 8
.text
.macro cellbin value
    vdivps \value,\value,zmm8
    vaddps \value,\value,zmm26
    vmulps \value,\value,zmm29
    vcvttps2dq \value,\value
    vpmaxsd \value,\value,zmm25
    vpminsd \value,\value,zmm30
.endm
# size_t worker_peri_starcells16(const float *rays,uint32_t *offsets,size_t count,
#                         const CellArgs *params)
# Convert the fixed six-face catalogue index to per-packet lists. Broad
# packets take a 16-way sorted union, preserving global source order.
.balign 32
.local worker_peri_starcells16
.type worker_peri_starcells16,@function
worker_peri_starcells16:
    push rbx
    push r12
    push r13
    push r14
    push r15
    mov r12,rdi
    mov r13,rsi
    mov r14,rdx
    mov r15,rcx
    mov r8,[rcx]
    mov r9,[rcx+8]
    mov r10,[rcx+16]
    mov r11,[rcx+24]
    mov DWORD PTR [r13],0
    xor ebx,ebx
    test r14,r14
    jz .Lskyasm1_cell_end
    vxorps xmm25,xmm25,xmm25
    vbroadcastss zmm26,DWORD PTR [rip+.Lskyasm1_one]
    vpbroadcastd zmm27,DWORD PTR [rip+.Lskyasm1_i1]
    vpbroadcastd zmm28,DWORD PTR [rip+.Lskyasm1_abs]
    vbroadcastss zmm29,DWORD PTR [rip+.Lskyasm1_halfside]
    vpbroadcastd zmm30,DWORD PTR [rip+.Lskyasm1_maxbin]
    vpbroadcastd zmm31,DWORD PTR [rip+.Lskyasm1_side]
    vpbroadcastd zmm20,DWORD PTR [rip+.Lskyasm1_i8]
    vpbroadcastd zmm21,DWORD PTR [rip+.Lskyasm1_face]
    vbroadcastss zmm24,DWORD PTR [rip+.Lskyasm1_reach]
    cmp DWORD PTR [r15+32],0
    je .Lskyasm1_reach_ready
    vbroadcastss zmm0,DWORD PTR [rip+.Lskyasm1_spread]
    vdivps zmm0,zmm0,DWORD PTR [r15+36]{1to16}
    vsubps zmm0,zmm0,DWORD PTR [rip+.Lskyasm1_floorSupport]{1to16}
    vmaxps zmm0,zmm0,zmm25
    vsubps zmm24,zmm24,zmm0
    vmaxps zmm24,zmm24,zmm25
.Lskyasm1_reach_ready:
    vmulps zmm24,zmm24,zmm24
.balign 16
.Lskyasm1_cell_packet:
    vmovups zmm0,[r12]
    vmovups zmm1,[r12+64]
    vmovups zmm2,[r12+128]
    vbroadcastss zmm3,DWORD PTR [r12+32]
    vbroadcastss zmm4,DWORD PTR [r12+96]
    vbroadcastss zmm5,DWORD PTR [r12+160]
    vsubps zmm3,zmm0,zmm3
    vsubps zmm4,zmm1,zmm4
    vsubps zmm5,zmm2,zmm5
    vmulps zmm3,zmm3,zmm3
    vmulps zmm4,zmm4,zmm4
    vmulps zmm5,zmm5,zmm5
    vaddps zmm3,zmm3,zmm4
    vaddps zmm3,zmm3,zmm5
    vcmpps k7,zmm24,zmm3,17
    # y wins a y-z tie, x wins every tie involving x.
    vandps zmm3,zmm0,zmm28
    vandps zmm4,zmm1,zmm28
    vandps zmm5,zmm2,zmm28
    vcmpps k1,zmm3,zmm4,17
    vcmpps k1{k1},zmm5,zmm4,18
    vcmpps k2,zmm3,zmm5,17
    vcmpps k2{k2},zmm4,zmm5,17
    vmovaps zmm6,zmm1
    vmovaps zmm7,zmm2
    vmovaps zmm8,zmm3
    vmovaps zmm9,zmm0
    vxorps xmm10,xmm10,xmm10
    vmovaps zmm6{k1},zmm2
    vmovaps zmm7{k1},zmm0
    vmovaps zmm8{k1},zmm4
    vmovaps zmm9{k1},zmm1
    mov eax,2
    vpbroadcastd zmm10{k1},eax
    vmovaps zmm6{k2},zmm0
    vmovaps zmm7{k2},zmm1
    vmovaps zmm8{k2},zmm5
    vmovaps zmm9{k2},zmm2
    mov eax,4
    vpbroadcastd zmm10{k2},eax
    vcmpps k3,zmm9,zmm25,17
    vpaddd zmm10{k3},zmm10,zmm27
    cellbin zmm6
    cellbin zmm7
    vpmulld zmm10,zmm10,zmm21
    vpmulld zmm7,zmm7,zmm31
    vpaddd zmm10,zmm10,zmm7
    vpaddd zmm10,zmm10,zmm6
    kortestw k7,k7
    jnz .Lskyasm1_cell_broad
    vpermd zmm0,zmm20,zmm10
    vmovd eax,xmm0
    mov ecx,[r8+rax*4+4]
    mov edx,[r8+rax*4]
    sub ecx,edx
    jz .Lskyasm1_cell_next
    lea rax,[rbx+rcx]
    cmp rax,r11
    ja .Lskyasm1_cell_count
    test r10,r10
    jz .Lskyasm1_cell_count
    lea rsi,[r9+rdx*4]
    lea rdi,[r10+rbx*4]
    # Short packets are common, avoid string setup for single IDs.
    cmp ecx,1
    ja .Lskyasm1_cell_block
    mov edx,[rsi]
    mov [rdi],edx
    jmp .Lskyasm1_cell_count
.Lskyasm1_cell_block:
    rep movsd
.Lskyasm1_cell_count:
    mov rbx,rax
    jmp .Lskyasm1_cell_next
.Lskyasm1_cell_broad:
    kxnorw k1,k1,k1
    vpgatherdd zmm15{k1},DWORD PTR [r8+zmm10*4]
    kxnorw k1,k1,k1
    vpgatherdd zmm16{k1},DWORD PTR [r8+zmm10*4+4]
.Lskyasm1_cell_merge:
    vpcmpud k1,zmm15,zmm16,1
    kortestw k1,k1
    jz .Lskyasm1_cell_next
    vpternlogd zmm3,zmm3,zmm3,255
    vpgatherdd zmm3{k1},DWORD PTR [r9+zmm15*4]
    vextracti64x4 ymm5,zmm3,1
    vpminud ymm5,ymm5,ymm3
    vextracti128 xmm6,ymm5,1
    vpminud xmm5,xmm5,xmm6
    vpshufd xmm6,xmm5,0x4e
    vpminud xmm5,xmm5,xmm6
    vpshufd xmm6,xmm5,0xb1
    vpminud xmm5,xmm5,xmm6
    vpbroadcastd zmm5,xmm5
    vpcmpeqd k2,zmm3,zmm5
    vpaddd zmm15{k2},zmm15,zmm27
    test r10,r10
    jz .Lskyasm1_cell_inc
    cmp rbx,r11
    jae .Lskyasm1_cell_inc
    vmovd DWORD PTR [r10+rbx*4],xmm5
.Lskyasm1_cell_inc:
    inc rbx
    jmp .Lskyasm1_cell_merge
.Lskyasm1_cell_next:
    mov rax,rbx
    shr rax,32
    jnz .Lskyasm1_cell_fail
    add r13,4
    mov [r13],ebx
    add r12,256
    dec r14
    jnz .Lskyasm1_cell_packet
.Lskyasm1_cell_end:
    mov rax,rbx
    vzeroupper
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbx
    ret
.Lskyasm1_cell_fail:
    mov rbx,-1
    jmp .Lskyasm1_cell_end
.size worker_peri_starcells16,.-worker_peri_starcells16
.section .rodata
.balign 64
.Lskyasm1_middleOffset: .long 32,288,544,800,1056,1312,1568,1824,2080,2336,2592,2848,3104,3360,3616,3872
.Lskyasm1_skyScale: .long 0x3c2b9363       # photometry::skyScale
.text
.macro subsetfade out,scale
    vmulps \out,zmm9,zmm12
    vsubps \out,\out,zmm20
    vmulps \out,\out,DWORD PTR [rip+\scale]{1to16}
    vmaxps \out,\out,zmm21
    vminps \out,\out,zmm20
    vmulps zmm15,\out,\out
    vmulps zmm16,\out,DWORD PTR [rip+.Lskyasm1_two]{1to16}
    vbroadcastss zmm17,DWORD PTR [rip+.Lskyasm1_three]
    vsubps zmm16,zmm17,zmm16
    vmulps \out,zmm15,zmm16
.endm
# Fast paths for the survey's 1080p pinhole camera, tanHalf <= 0.55.
# Every ray lies within .00825 of lane 8, including packets by the edges.
# Params is three pointers to immutable offsets, ids and Sample records.
# The fifth arg to the incident variant points to float atlas packets x,y,z,t.
.balign 32
.local worker_peri_starsindexed16
.type worker_peri_starsindexed16,@function
worker_peri_starsindexed16:
    xor r8d,r8d
    jmp .Lskyasm1_fused_entry
.size worker_peri_starsindexed16,.-worker_peri_starsindexed16
.local worker_peri_starsincident16
.type worker_peri_starsincident16,@function
worker_peri_starsincident16:
.Lskyasm1_fused_entry:
    test rdx,rdx
    jz .Lskyasm1_fused_empty
    push rbx
    push r12
    push r13
    push r14
    push r15
    sub rsp,128
    mov r12,[rcx]
    mov r9,[rcx+8]
    mov r10,[rcx+16]
    vbroadcastss zmm20,DWORD PTR [rip+.Lskyasm1_one]
    vxorps xmm21,xmm21,xmm21
    vbroadcastss zmm22,DWORD PTR [rip+.Lskyasm1_a2]
    vmovdqa32 zmm23,[rip+.Lskyasm1_middleOffset]
    vpbroadcastd zmm24,DWORD PTR [rip+.Lskyasm1_face]
    vxorps xmm25,xmm25,xmm25
    vmovaps zmm26,zmm20
    vpbroadcastd zmm27,DWORD PTR [rip+.Lskyasm1_i1]
    vpbroadcastd zmm28,DWORD PTR [rip+.Lskyasm1_abs]
    vbroadcastss zmm29,DWORD PTR [rip+.Lskyasm1_halfside]
    vpbroadcastd zmm30,DWORD PTR [rip+.Lskyasm1_maxbin]
    vpbroadcastd zmm31,DWORD PTR [rip+.Lskyasm1_side]
.balign 16
.Lskyasm1_fused_lookup:
    mov r13d,16
    cmp rdx,r13
    cmovb r13,rdx
    vpbroadcastd zmm4,r13d
    vmovdqa32 zmm5,[rip+.Lskyasm1_lanes]
    vpcmpud k5,zmm5,zmm4,1
    vxorps xmm0,xmm0,xmm0
    vxorps xmm1,xmm1,xmm1
    vmovaps zmm2,zmm20
    kmovw k1,k5
    vgatherdps zmm0{k1},DWORD PTR [rdi+zmm23]
    kmovw k1,k5
    vgatherdps zmm1{k1},DWORD PTR [rdi+zmm23+64]
    kmovw k1,k5
    vgatherdps zmm2{k1},DWORD PTR [rdi+zmm23+128]
    # Branchless cube selection across 16 packet centres.
    vandps zmm3,zmm0,zmm28
    vandps zmm4,zmm1,zmm28
    vandps zmm5,zmm2,zmm28
    vcmpps k1,zmm3,zmm4,17
    vcmpps k1{k1},zmm5,zmm4,18
    vcmpps k2,zmm3,zmm5,17
    vcmpps k2{k2},zmm4,zmm5,17
    vmovaps zmm6,zmm1
    vmovaps zmm7,zmm2
    vmovaps zmm8,zmm3
    vmovaps zmm9,zmm0
    vxorps xmm10,xmm10,xmm10
    vmovaps zmm6{k1},zmm2
    vmovaps zmm7{k1},zmm0
    vmovaps zmm8{k1},zmm4
    vmovaps zmm9{k1},zmm1
    mov eax,2
    vpbroadcastd zmm10{k1},eax
    vmovaps zmm6{k2},zmm0
    vmovaps zmm7{k2},zmm1
    vmovaps zmm8{k2},zmm5
    vmovaps zmm9{k2},zmm2
    mov eax,4
    vpbroadcastd zmm10{k2},eax
    vcmpps k3,zmm9,zmm25,17
    vpaddd zmm10{k3},zmm10,zmm27
    cellbin zmm6
    cellbin zmm7
    vpmulld zmm10,zmm10,zmm24
    vpmulld zmm7,zmm7,zmm31
    vpaddd zmm10,zmm10,zmm7
    vpaddd zmm10,zmm10,zmm6
    kmovw k1,k5
    vpgatherdd zmm15{k1},DWORD PTR [r12+zmm10*4]
    kmovw k1,k5
    vpgatherdd zmm16{k1},DWORD PTR [r12+zmm10*4+4]
    vmovdqu32 [rsp],zmm15
    vmovdqu32 [rsp+64],zmm16
    xor ebx,ebx
.balign 16
.Lskyasm1_fused_packet:
    mov r14d,[rsp+rbx*4]
    mov r15d,[rsp+rbx*4+64]
    vmovups zmm0,[rdi]
    vmovups zmm1,[rdi+64]
    vmovups zmm2,[rdi+128]
    vxorps xmm3,xmm3,xmm3
    vxorps xmm4,xmm4,xmm4
    vxorps xmm5,xmm5,xmm5
    xor ecx,ecx
    cmp r14d,r15d
    jae .Lskyasm1_fused_store
.balign 16
.Lskyasm1_fused_point:
    mov eax,[r9+r14*4]
    imul r11,rax,48
    add r11,r10
    vsubps zmm6,zmm0,DWORD PTR [r11]{1to16}
    vsubps zmm7,zmm1,DWORD PTR [r11+4]{1to16}
    vsubps zmm8,zmm2,DWORD PTR [r11+8]{1to16}
    vbroadcastss zmm10,DWORD PTR [r11+44]
    vmulps zmm6,zmm6,zmm6
    vmulps zmm7,zmm7,zmm7
    vmulps zmm8,zmm8,zmm8
    vmulps zmm10,zmm10,zmm10
    vaddps zmm9,zmm6,zmm7
    vaddps zmm9,zmm9,zmm8
    vcmpps k1,zmm9,zmm10,17
    kortestw k1,k1
    jz .Lskyasm1_fused_next
    # Delay the cone divisions until the first hit in a packet.
    test ecx,ecx
    jnz .Lskyasm1_fused_filter
    mov ecx,1
    vbroadcastss zmm18,DWORD PTR [rip+.Lskyasm1_cone]
    vmulps zmm18,zmm18,[rdi+192]
    vmulps zmm18,zmm18,zmm18
    vaddps zmm18,zmm18,DWORD PTR [rip+.Lskyasm1_eps]{1to16}
    vdivps zmm18,zmm20,zmm18
    vmulps zmm19,zmm18,DWORD PTR [rip+.Lskyasm1_moff]{1to16}
.Lskyasm1_fused_filter:
    vdivps zmm12,zmm20,zmm10
    vmulps zmm11,zmm9,zmm18
    vaddps zmm11,zmm20,zmm11
    vmulps zmm11,zmm11,zmm11
    vmulps zmm11,zmm11,zmm11
    vdivps zmm11,zmm19,zmm11
    vmulps zmm13,zmm22,zmm12
    vaddps zmm13,zmm20,zmm13
    vmulps zmm13,zmm13,DWORD PTR [rip+.Lskyasm1_base]{1to16}
    subsetfade zmm14,.Lskyasm1_b70
    vmulps zmm11,zmm11,zmm14
    vaddps zmm10,zmm22,zmm9
    vmulps zmm10,zmm10,zmm10
    subsetfade zmm14,.Lskyasm1_b75
    vmulps zmm14,zmm13,zmm14
    vdivps zmm14,zmm14,zmm10
    vmulps zmm11,zmm11,DWORD PTR [rip+.Lskyasm1_core]{1to16}
    vmulps zmm14,zmm14,DWORD PTR [rip+.Lskyasm1_wing]{1to16}
    vaddps zmm11,zmm11,zmm14
    vmulps zmm6,zmm11,DWORD PTR [r11+32]{1to16}
    vmulps zmm7,zmm11,DWORD PTR [r11+36]{1to16}
    vmulps zmm8,zmm11,DWORD PTR [r11+40]{1to16}
    vaddps zmm3,zmm3,zmm6
    vaddps zmm4,zmm4,zmm7
    vaddps zmm5,zmm5,zmm8
.Lskyasm1_fused_next:
    inc r14d
    cmp r14d,r15d
    jb .Lskyasm1_fused_point
.Lskyasm1_fused_store:
    test r8,r8
    jz .Lskyasm1_fused_rgb
    vmovups zmm6,[r8]
    vmovups zmm7,[r8+64]
    vmovups zmm8,[r8+128]
    vmovups zmm9,[rdi+192]
    vmulps zmm6,zmm6,zmm6
    vmulps zmm7,zmm7,zmm7
    vmulps zmm8,zmm8,zmm8
    vmulps zmm6,zmm6,DWORD PTR [rip+.Lskyasm1_skyScale]{1to16}
    vmulps zmm7,zmm7,DWORD PTR [rip+.Lskyasm1_skyScale]{1to16}
    vmulps zmm8,zmm8,DWORD PTR [rip+.Lskyasm1_skyScale]{1to16}
    vmovups [rsi],zmm0
    vmovups [rsi+64],zmm1
    vmovups [rsi+128],zmm2
    vmovups [rsi+192],zmm9
    vaddps zmm3,zmm6,zmm3
    vaddps zmm4,zmm7,zmm4
    vaddps zmm5,zmm8,zmm5
    add rsi,256
    add r8,256
.Lskyasm1_fused_rgb:
    vmovups [rsi],zmm3
    vmovups [rsi+64],zmm4
    vmovups [rsi+128],zmm5
    add rsi,192
    add rdi,256
    inc ebx
    cmp ebx,r13d
    jb .Lskyasm1_fused_packet
    sub rdx,r13
    jnz .Lskyasm1_fused_lookup
    add rsp,128
    pop r15
    pop r14
    pop r13
    pop r12
    pop rbx
    vzeroupper
.Lskyasm1_fused_empty:
    ret
.size worker_peri_starsincident16,.-worker_peri_starsincident16
.section .note.GNU-stack,"",@progbits

.purgem aperture
.purgem axis
.purgem cellbin
.purgem cross3
.purgem dual
.purgem endpoint
.purgem gather
.purgem lensdot
.purgem platedot
.purgem projdot
.purgem scatter
.purgem starfade
.purgem subsetfade
.purgem weights
 .att_syntax prefix
 .popsection
)PSKY");
// a_giant/orbit_safe.S sha256 1229af7d0f29072133ce52485a91fc84780b87f5f667a4a6c13fc6bc6454ae5d
asm(R"PSKY(
 .pushsection .text
/* Generated by emit_safe.py. SysV AVX-512. Both native paths embedded.
 * Use bounded integer extraction only when its coordinate proof applies.
 * Public column calls retain every original signed zero. */
.intel_syntax noprefix
.section .rodata
.balign 16
.Lskyasm2_domain_abs: .long 0x7fffffff,0x7fffffff,0x7fffffff,0x7fffffff
.Lskyasm2_domain_max: .float 128,128,128,2
.Lskyasm2_domain_min2: .float 248.0625
.text
.p2align 5
.local worker_peri_giant_column16
.type worker_peri_giant_column16,@function
worker_peri_giant_column16:
    jmp .Lskyasm2_general_giant_column16
.size worker_peri_giant_column16,.-worker_peri_giant_column16

.p2align 5
.local worker_peri_giant16
.type worker_peri_giant16,@function
worker_peri_giant16:
    test rdx, rdx
    jz .Lskyasm2_domain_done
    mov eax, [rcx+60]
    and eax, 0x7fffffff
    cmp eax, 0x4a800000
    ja .Lskyasm2_general_giant16
    vmovups xmm0, [rcx]
    vandps xmm1, xmm0, [rip+.Lskyasm2_domain_abs]
    vcmpps xmm2, xmm1, [rip+.Lskyasm2_domain_max], 18
    vmovmskps eax, xmm2
    cmp eax, 15
    jne .Lskyasm2_general_giant16
    vmulps xmm1, xmm0, xmm0
    vshufps xmm2, xmm1, xmm1, 0x55
    vshufps xmm3, xmm1, xmm1, 0xaa
    vaddss xmm1, xmm1, xmm2
    vaddss xmm1, xmm1, xmm3
    vucomiss xmm1, [rip+.Lskyasm2_domain_min2]
    jb .Lskyasm2_general_giant16
    jmp .Lskyasm2_orbital_giant16
.Lskyasm2_domain_done:
    ret
.size worker_peri_giant16,.-worker_peri_giant16

/* Perihelion procedural Aurelia. Generated by emit_giant.py --orbit.
     * System V x86-64 AVX-512, all addresses local or relative.
     * See ABI.md for the two packed input and output layouts.
     * rdi input, rsi output, rdx packet count, rcx parameters,
     * r8 aligned frame, eax remaining march steps. */
.intel_syntax noprefix
.text
.equ .Lskyasm2_orbital_Gspill, 3392
.equ .Lskyasm2_orbital_Gframe, 3456
/* r8+   0  up.x */
/* r8+  64  up.y */
/* r8+ 128  up.z */
/* r8+ 192  q */
/* r8+ 256  strength */
/* r8+ 320  flow.x */
/* r8+ 384  flow.y */
/* r8+ 448  flow.z */
/* r8+ 512  point.x */
/* r8+ 576  point.y */
/* r8+ 640  point.z */
/* r8+ 704  tone.x */
/* r8+ 768  tone.y */
/* r8+ 832  tone.z */
/* r8+ 896  ceiling */
/* r8+ 960  crown */
/* r8+1024  dark */
/* r8+1088  wall */
/* r8+1152  heat */
/* r8+1216  day */
/* r8+1280  mu */
/* r8+1344  phase */
/* r8+1408  range */
/* r8+1472  end */
/* r8+1536  first */
/* r8+1600  sum.x */
/* r8+1664  sum.y */
/* r8+1728  sum.z */
/* r8+1792  remain */
/* r8+1856  opacity */
/* r8+1920  pos.x */
/* r8+1984  pos.y */
/* r8+2048  pos.z */
/* r8+2112  h */
/* r8+2176  solar */
/* r8+2240  width */
/* r8+2304  adv.x */
/* r8+2368  adv.y */
/* r8+2432  adv.z */
/* r8+2496  a */
/* r8+2560  b */
/* r8+2624  lift */
/* r8+2688  e */
/* r8+2752  w.x */
/* r8+2816  w.y */
/* r8+2880  w.z */
/* r8+2944  f */
/* r8+3008  detail */
/* r8+3072  micro */
/* r8+3136  gap */
/* r8+3200  body */
/* r8+3264  cover */
/* r8+3328  step */
.p2align 5
.Lskyasm2_orbital_giant_column:
    /* Aurelia::column. Latitude jets and the central vortex. */
    vmovups zmm0, [r8+0]
    vbroadcastss zmm1, DWORD PTR [rcx+12]
    vmulps zmm2, zmm0, zmm1
    vmovups zmm3, [r8+64]
    vbroadcastss zmm4, DWORD PTR [rcx+16]
    vmulps zmm5, zmm3, zmm4
    vaddps zmm5, zmm2, zmm5
    vmovups zmm2, [r8+128]
    vbroadcastss zmm6, DWORD PTR [rcx+20]
    vmulps zmm7, zmm2, zmm6
    vaddps zmm7, zmm5, zmm7
    vmulps zmm5, zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G0]{1to16}
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G1]
    vmulps zmm5, zmm5, zmm8
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G2]
    vaddps zmm5, zmm5, zmm9
    vrndscaleps zmm10, zmm5, 1
    vsubps zmm10, zmm5, zmm10
    vsubps zmm10, zmm10, zmm9
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G3]
    vandps zmm11, zmm10, zmm5
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_orbital_G4]
    vmulps zmm11, zmm12, zmm11
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_orbital_G5]
    vsubps zmm11, zmm13, zmm11
    vmulps zmm11, zmm10, zmm11
    vandps zmm10, zmm11, zmm5
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_orbital_G6]
    vmulps zmm10, zmm14, zmm10
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_orbital_G7]
    vaddps zmm10, zmm15, zmm10
    vmulps zmm10, zmm11, zmm10
    vmulps zmm11, zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G8]{1to16}
    vmulps zmm11, zmm11, zmm8
    vaddps zmm11, zmm11, zmm9
    vrndscaleps zmm16, zmm11, 1
    vsubps zmm16, zmm11, zmm16
    vsubps zmm16, zmm16, zmm9
    vandps zmm11, zmm16, zmm5
    vmulps zmm11, zmm12, zmm11
    vsubps zmm11, zmm13, zmm11
    vmulps zmm11, zmm16, zmm11
    vandps zmm16, zmm11, zmm5
    vmulps zmm16, zmm14, zmm16
    vaddps zmm16, zmm15, zmm16
    vmulps zmm16, zmm11, zmm16
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G9]
    vmulps zmm16, zmm11, zmm16
    vaddps zmm16, zmm10, zmm16
    vmulps zmm7, zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G10]{1to16}
    vmulps zmm7, zmm7, zmm8
    vaddps zmm7, zmm7, zmm9
    vrndscaleps zmm10, zmm7, 1
    vsubps zmm10, zmm7, zmm10
    vsubps zmm10, zmm10, zmm9
    vandps zmm7, zmm10, zmm5
    vmulps zmm7, zmm12, zmm7
    vsubps zmm7, zmm13, zmm7
    vmulps zmm7, zmm10, zmm7
    vandps zmm10, zmm7, zmm5
    vmulps zmm10, zmm14, zmm10
    vaddps zmm10, zmm15, zmm10
    vmulps zmm10, zmm7, zmm10
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G11]
    vmulps zmm10, zmm7, zmm10
    vaddps zmm10, zmm16, zmm10
    vmulps zmm16, zmm4, zmm2
    vmulps zmm7, zmm6, zmm3
    vsubps zmm7, zmm16, zmm7
    vmulps zmm6, zmm6, zmm0
    vmulps zmm16, zmm1, zmm2
    vsubps zmm16, zmm6, zmm16
    vmulps zmm1, zmm1, zmm3
    vmulps zmm4, zmm4, zmm0
    vsubps zmm4, zmm1, zmm4
    vmulps zmm7, zmm7, zmm10
    vmulps zmm16, zmm16, zmm10
    vmulps zmm10, zmm4, zmm10
    vbroadcastss zmm4, DWORD PTR [rcx+36]
    vmulps zmm1, zmm0, zmm4
    vbroadcastss zmm6, DWORD PTR [rcx+40]
    vmulps zmm11, zmm3, zmm6
    vaddps zmm11, zmm1, zmm11
    vbroadcastss zmm1, DWORD PTR [rcx+44]
    vmulps zmm17, zmm2, zmm1
    vaddps zmm17, zmm11, zmm17
    vmulps zmm17, zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G12]{1to16}
    vbroadcastss zmm11, DWORD PTR [rcx+48]
    vmulps zmm18, zmm0, zmm11
    vbroadcastss zmm19, DWORD PTR [rcx+52]
    vmulps zmm20, zmm3, zmm19
    vaddps zmm20, zmm18, zmm20
    vbroadcastss zmm18, DWORD PTR [rcx+56]
    vmulps zmm21, zmm2, zmm18
    vaddps zmm21, zmm20, zmm21
    vmulps zmm21, zmm21, DWORD PTR [rip+.Lskyasm2_orbital_G13]{1to16}
    vmulps zmm20, zmm17, zmm17
    vmulps zmm22, zmm21, zmm21
    vaddps zmm22, zmm20, zmm22
    vmulps zmm20, zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G14]{1to16}
    vmulps zmm23, zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G15]{1to16}
    vaddps zmm23, zmm20, zmm23
    vmulps zmm20, zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G16]{1to16}
    vaddps zmm20, zmm23, zmm20
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_orbital_G17]
    vxorps zmm20, zmm20, zmm23
    vbroadcastss zmm24, DWORD PTR [rip+.Lskyasm2_orbital_G18]
    vmaxps zmm20, zmm24, zmm20
    vmulps zmm20, zmm20, DWORD PTR [rip+.Lskyasm2_orbital_G19]{1to16}
    vaddps zmm20, zmm22, zmm20
    vmaxps zmm20, zmm20, zmm24
    vsqrtps zmm20, zmm20
    vsubps zmm22, zmm20, DWORD PTR [rip+.Lskyasm2_orbital_G20]{1to16}
    vmulps zmm22, zmm22, DWORD PTR [rip+.Lskyasm2_orbital_G21]{1to16}
    vmaxps zmm22, zmm22, zmm24
    vbroadcastss zmm25, DWORD PTR [rip+.Lskyasm2_orbital_G22]
    vminps zmm22, zmm22, zmm25
    vmulps zmm26, zmm22, zmm22
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_orbital_G23]
    vmulps zmm22, zmm27, zmm22
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_orbital_G24]
    vsubps zmm22, zmm27, zmm22
    vmulps zmm22, zmm26, zmm22
    vmovaps [r8+192], zmm20
    vmovaps [r8+256], zmm22
    vcmpps k5, zmm24, zmm22, 17
    vmovaps [r8+320], zmm7
    vmovaps [r8+384], zmm16
    vmovaps [r8+448], zmm10
    vbroadcastss zmm24, DWORD PTR [rip+.Lskyasm2_orbital_G25]
    vbroadcastss zmm26, DWORD PTR [rcx+60]
    vmulps zmm27, zmm24, zmm26
    vbroadcastss zmm28, DWORD PTR [rip+.Lskyasm2_orbital_G26]
    vmulps zmm27, zmm27, zmm28
    vmulps zmm29, zmm7, zmm27
    vmulps zmm30, zmm16, zmm27
    vmulps zmm27, zmm10, zmm27
    vaddps zmm29, zmm0, zmm29
    vaddps zmm30, zmm3, zmm30
    vaddps zmm27, zmm2, zmm27
    vmovaps [r8+512], zmm29
    vmovaps [r8+576], zmm30
    vmovaps [r8+640], zmm27
    kortestw k5, k5
    jz .Lskyasm2_orbital_orbit_spins
    vmulps zmm20, zmm20, zmm20
    vmulps zmm20, zmm20, DWORD PTR [rip+.Lskyasm2_orbital_G27]{1to16}
    vaddps zmm20, zmm25, zmm20
    vbroadcastss zmm25, DWORD PTR [rip+.Lskyasm2_orbital_G28]
    vmulps zmm25, zmm25, zmm26
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_orbital_G29]
    vaddps zmm25, zmm27, zmm25
    vmulps zmm25, zmm25, zmm22
    vdivps zmm25, zmm25, zmm20
    vmulps zmm27, zmm25, zmm8
    vaddps zmm27, zmm27, zmm9
    vrndscaleps zmm30, zmm27, 1
    vsubps zmm30, zmm27, zmm30
    vsubps zmm30, zmm30, zmm9
    vandps zmm27, zmm30, zmm5
    vmulps zmm27, zmm12, zmm27
    vsubps zmm27, zmm13, zmm27
    vmulps zmm27, zmm30, zmm27
    vandps zmm30, zmm27, zmm5
    vmulps zmm30, zmm14, zmm30
    vaddps zmm30, zmm15, zmm30
    vmulps zmm30, zmm27, zmm30
    vaddps zmm25, zmm25, DWORD PTR [rip+.Lskyasm2_orbital_G30]{1to16}
    vmulps zmm8, zmm25, zmm8
    vaddps zmm8, zmm8, zmm9
    vrndscaleps zmm25, zmm8, 1
    vsubps zmm25, zmm8, zmm25
    vsubps zmm9, zmm25, zmm9
    vandps zmm25, zmm9, zmm5
    vmulps zmm25, zmm12, zmm25
    vsubps zmm25, zmm13, zmm25
    vmulps zmm25, zmm9, zmm25
    vandps zmm5, zmm25, zmm5
    vmulps zmm5, zmm14, zmm5
    vaddps zmm5, zmm15, zmm5
    vmulps zmm5, zmm25, zmm5
    vxorps zmm23, zmm21, zmm23
    vmulps zmm23, zmm23, DWORD PTR [rip+.Lskyasm2_orbital_G31]{1to16}
    vmulps zmm25, zmm4, zmm23
    vmulps zmm15, zmm6, zmm23
    vmulps zmm23, zmm1, zmm23
    vmulps zmm14, zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G32]{1to16}
    vmulps zmm9, zmm11, zmm14
    vmulps zmm13, zmm19, zmm14
    vmulps zmm14, zmm18, zmm14
    vaddps zmm9, zmm25, zmm9
    vaddps zmm13, zmm15, zmm13
    vaddps zmm14, zmm23, zmm14
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_orbital_G33]
    vdivps zmm20, zmm23, zmm20
    vmulps zmm9, zmm9, zmm20
    vmulps zmm13, zmm13, zmm20
    vmulps zmm20, zmm14, zmm20
    vsubps zmm9, zmm9, zmm7
    vsubps zmm13, zmm13, zmm16
    vsubps zmm20, zmm20, zmm10
    vmulps zmm9, zmm9, zmm22
    vmulps zmm13, zmm13, zmm22
    vmulps zmm22, zmm20, zmm22
    vaddps zmm9, zmm7, zmm9
    vaddps zmm13, zmm16, zmm13
    vaddps zmm22, zmm10, zmm22
    vmovaps [r8+320], zmm9
    vmovaps [r8+384], zmm13
    vmovaps [r8+448], zmm22
    vmulps zmm26, zmm24, zmm26
    vmulps zmm28, zmm26, zmm28
    vmulps zmm9, zmm9, zmm28
    vmulps zmm13, zmm13, zmm28
    vmulps zmm28, zmm22, zmm28
    vaddps zmm9, zmm0, zmm9
    vaddps zmm13, zmm3, zmm13
    vaddps zmm28, zmm2, zmm28
    vmulps zmm2, zmm17, zmm5
    vmulps zmm3, zmm21, zmm30
    vsubps zmm3, zmm2, zmm3
    vsubps zmm3, zmm3, zmm17
    vmulps zmm3, zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G34]{1to16}
    vmulps zmm4, zmm4, zmm3
    vmulps zmm6, zmm6, zmm3
    vmulps zmm3, zmm1, zmm3
    vaddps zmm4, zmm9, zmm4
    vaddps zmm6, zmm13, zmm6
    vaddps zmm3, zmm28, zmm3
    vmulps zmm30, zmm17, zmm30
    vmulps zmm5, zmm21, zmm5
    vaddps zmm5, zmm30, zmm5
    vsubps zmm21, zmm5, zmm21
    vmulps zmm21, zmm21, DWORD PTR [rip+.Lskyasm2_orbital_G35]{1to16}
    vmulps zmm11, zmm11, zmm21
    vmulps zmm19, zmm19, zmm21
    vmulps zmm21, zmm18, zmm21
    vaddps zmm11, zmm4, zmm11
    vaddps zmm19, zmm6, zmm19
    vaddps zmm21, zmm3, zmm21
    /* Backtrace the four secondary vortices. */
    vmovaps [r8+512], zmm11
    vmovaps [r8+576], zmm19
    vmovaps [r8+640], zmm21
.Lskyasm2_orbital_orbit_spins:
    vmovups zmm0, [r8+512]
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G36]
    vsubps zmm2, zmm0, zmm1
    vmovups zmm3, [r8+576]
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G37]
    vsubps zmm5, zmm3, zmm4
    vmovups zmm6, [r8+640]
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G38]
    vsubps zmm8, zmm6, zmm7
    vmulps zmm2, zmm2, zmm2
    vmulps zmm5, zmm5, zmm5
    vaddps zmm5, zmm2, zmm5
    vmulps zmm8, zmm8, zmm8
    vaddps zmm8, zmm5, zmm8
    vmaxps zmm8, zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G18]{1to16}
    vsqrtps zmm8, zmm8
    vdivps zmm8, zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G39]{1to16}
    vmulps zmm8, zmm8, zmm8
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G40]
    vmulps zmm8, zmm5, zmm8
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G22]
    vaddps zmm8, zmm5, zmm8
    vmulps zmm2, zmm8, zmm8
    vmulps zmm2, zmm2, zmm2
    vmulps zmm8, zmm2, zmm8
    vdivps zmm8, zmm5, zmm8
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G41]
    vmulps zmm8, zmm2, zmm8
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G3]
    vandps zmm9, zmm8, zmm2
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G42]
    vcmpps k4, zmm10, zmm9, 17
    kortestw k4, k4
    jz .Lskyasm2_orbital_orbit_spin0
    vmulps zmm9, zmm4, zmm6
    vmulps zmm10, zmm7, zmm3
    vsubps zmm10, zmm9, zmm10
    vmulps zmm9, zmm7, zmm0
    vmulps zmm11, zmm1, zmm6
    vsubps zmm11, zmm9, zmm11
    vmulps zmm9, zmm1, zmm3
    vmulps zmm12, zmm4, zmm0
    vsubps zmm12, zmm9, zmm12
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G1]
    vmulps zmm13, zmm8, zmm9
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_orbital_G2]
    vaddps zmm13, zmm13, zmm14
    vrndscaleps zmm15, zmm13, 1
    vsubps zmm15, zmm13, zmm15
    vsubps zmm15, zmm15, zmm14
    vandps zmm13, zmm15, zmm2
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_orbital_G4]
    vmulps zmm13, zmm16, zmm13
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G5]
    vsubps zmm13, zmm17, zmm13
    vmulps zmm13, zmm15, zmm13
    vandps zmm15, zmm13, zmm2
    vbroadcastss zmm18, DWORD PTR [rip+.Lskyasm2_orbital_G6]
    vmulps zmm15, zmm18, zmm15
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_orbital_G7]
    vaddps zmm15, zmm19, zmm15
    vmulps zmm15, zmm13, zmm15
    vaddps zmm8, zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G30]{1to16}
    vmulps zmm9, zmm8, zmm9
    vaddps zmm9, zmm9, zmm14
    vrndscaleps zmm8, zmm9, 1
    vsubps zmm8, zmm9, zmm8
    vsubps zmm14, zmm8, zmm14
    vandps zmm8, zmm14, zmm2
    vmulps zmm8, zmm16, zmm8
    vsubps zmm8, zmm17, zmm8
    vmulps zmm8, zmm14, zmm8
    vandps zmm2, zmm8, zmm2
    vmulps zmm2, zmm18, zmm2
    vaddps zmm2, zmm19, zmm2
    vmulps zmm2, zmm8, zmm2
    vmulps zmm8, zmm10, zmm15
    vmulps zmm19, zmm11, zmm15
    vmulps zmm15, zmm12, zmm15
    vaddps zmm8, zmm0, zmm8
    vaddps zmm19, zmm3, zmm19
    vaddps zmm15, zmm6, zmm15
    vmulps zmm6, zmm4, zmm12
    vmulps zmm3, zmm7, zmm11
    vsubps zmm3, zmm6, zmm3
    vmulps zmm7, zmm7, zmm10
    vmulps zmm12, zmm1, zmm12
    vsubps zmm12, zmm7, zmm12
    vmulps zmm11, zmm1, zmm11
    vmulps zmm10, zmm4, zmm10
    vsubps zmm10, zmm11, zmm10
    vsubps zmm2, zmm5, zmm2
    vmulps zmm3, zmm3, zmm2
    vmulps zmm12, zmm12, zmm2
    vmulps zmm2, zmm10, zmm2
    vaddps zmm3, zmm8, zmm3
    vaddps zmm12, zmm19, zmm12
    vaddps zmm2, zmm15, zmm2
    vmovaps [r8+512], zmm3
    vmovaps [r8+576], zmm12
    vmovaps [r8+640], zmm2
.Lskyasm2_orbital_orbit_spin0:
    vmovups zmm0, [r8+512]
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G43]
    vsubps zmm2, zmm0, zmm1
    vmovups zmm3, [r8+576]
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G44]
    vsubps zmm5, zmm3, zmm4
    vmovups zmm6, [r8+640]
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G45]
    vsubps zmm8, zmm6, zmm7
    vmulps zmm2, zmm2, zmm2
    vmulps zmm5, zmm5, zmm5
    vaddps zmm5, zmm2, zmm5
    vmulps zmm8, zmm8, zmm8
    vaddps zmm8, zmm5, zmm8
    vmaxps zmm8, zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G18]{1to16}
    vsqrtps zmm8, zmm8
    vdivps zmm8, zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G46]{1to16}
    vmulps zmm8, zmm8, zmm8
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G40]
    vmulps zmm8, zmm5, zmm8
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G22]
    vaddps zmm8, zmm5, zmm8
    vmulps zmm2, zmm8, zmm8
    vmulps zmm2, zmm2, zmm2
    vmulps zmm8, zmm2, zmm8
    vdivps zmm8, zmm5, zmm8
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G47]
    vmulps zmm8, zmm2, zmm8
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G3]
    vandps zmm9, zmm8, zmm2
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G42]
    vcmpps k4, zmm10, zmm9, 17
    kortestw k4, k4
    jz .Lskyasm2_orbital_orbit_spin1
    vmulps zmm9, zmm4, zmm6
    vmulps zmm10, zmm7, zmm3
    vsubps zmm10, zmm9, zmm10
    vmulps zmm9, zmm7, zmm0
    vmulps zmm11, zmm1, zmm6
    vsubps zmm11, zmm9, zmm11
    vmulps zmm9, zmm1, zmm3
    vmulps zmm12, zmm4, zmm0
    vsubps zmm12, zmm9, zmm12
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G1]
    vmulps zmm13, zmm8, zmm9
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_orbital_G2]
    vaddps zmm13, zmm13, zmm14
    vrndscaleps zmm15, zmm13, 1
    vsubps zmm15, zmm13, zmm15
    vsubps zmm15, zmm15, zmm14
    vandps zmm13, zmm15, zmm2
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_orbital_G4]
    vmulps zmm13, zmm16, zmm13
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G5]
    vsubps zmm13, zmm17, zmm13
    vmulps zmm13, zmm15, zmm13
    vandps zmm15, zmm13, zmm2
    vbroadcastss zmm18, DWORD PTR [rip+.Lskyasm2_orbital_G6]
    vmulps zmm15, zmm18, zmm15
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_orbital_G7]
    vaddps zmm15, zmm19, zmm15
    vmulps zmm15, zmm13, zmm15
    vaddps zmm8, zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G30]{1to16}
    vmulps zmm9, zmm8, zmm9
    vaddps zmm9, zmm9, zmm14
    vrndscaleps zmm8, zmm9, 1
    vsubps zmm8, zmm9, zmm8
    vsubps zmm14, zmm8, zmm14
    vandps zmm8, zmm14, zmm2
    vmulps zmm8, zmm16, zmm8
    vsubps zmm8, zmm17, zmm8
    vmulps zmm8, zmm14, zmm8
    vandps zmm2, zmm8, zmm2
    vmulps zmm2, zmm18, zmm2
    vaddps zmm2, zmm19, zmm2
    vmulps zmm2, zmm8, zmm2
    vmulps zmm8, zmm10, zmm15
    vmulps zmm19, zmm11, zmm15
    vmulps zmm15, zmm12, zmm15
    vaddps zmm8, zmm0, zmm8
    vaddps zmm19, zmm3, zmm19
    vaddps zmm15, zmm6, zmm15
    vmulps zmm6, zmm4, zmm12
    vmulps zmm3, zmm7, zmm11
    vsubps zmm3, zmm6, zmm3
    vmulps zmm7, zmm7, zmm10
    vmulps zmm12, zmm1, zmm12
    vsubps zmm12, zmm7, zmm12
    vmulps zmm11, zmm1, zmm11
    vmulps zmm10, zmm4, zmm10
    vsubps zmm10, zmm11, zmm10
    vsubps zmm2, zmm5, zmm2
    vmulps zmm3, zmm3, zmm2
    vmulps zmm12, zmm12, zmm2
    vmulps zmm2, zmm10, zmm2
    vaddps zmm3, zmm8, zmm3
    vaddps zmm12, zmm19, zmm12
    vaddps zmm2, zmm15, zmm2
    vmovaps [r8+512], zmm3
    vmovaps [r8+576], zmm12
    vmovaps [r8+640], zmm2
.Lskyasm2_orbital_orbit_spin1:
    vmovups zmm0, [r8+512]
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G48]
    vsubps zmm2, zmm0, zmm1
    vmovups zmm3, [r8+576]
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G49]
    vsubps zmm5, zmm3, zmm4
    vmovups zmm6, [r8+640]
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G50]
    vsubps zmm8, zmm6, zmm7
    vmulps zmm2, zmm2, zmm2
    vmulps zmm5, zmm5, zmm5
    vaddps zmm5, zmm2, zmm5
    vmulps zmm8, zmm8, zmm8
    vaddps zmm8, zmm5, zmm8
    vmaxps zmm8, zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G18]{1to16}
    vsqrtps zmm8, zmm8
    vdivps zmm8, zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G51]{1to16}
    vmulps zmm8, zmm8, zmm8
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G40]
    vmulps zmm8, zmm5, zmm8
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G22]
    vaddps zmm8, zmm5, zmm8
    vmulps zmm2, zmm8, zmm8
    vmulps zmm2, zmm2, zmm2
    vmulps zmm8, zmm2, zmm8
    vdivps zmm8, zmm5, zmm8
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G52]
    vmulps zmm8, zmm2, zmm8
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G3]
    vandps zmm9, zmm8, zmm2
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G42]
    vcmpps k4, zmm10, zmm9, 17
    kortestw k4, k4
    jz .Lskyasm2_orbital_orbit_spin2
    vmulps zmm9, zmm4, zmm6
    vmulps zmm10, zmm7, zmm3
    vsubps zmm10, zmm9, zmm10
    vmulps zmm9, zmm7, zmm0
    vmulps zmm11, zmm1, zmm6
    vsubps zmm11, zmm9, zmm11
    vmulps zmm9, zmm1, zmm3
    vmulps zmm12, zmm4, zmm0
    vsubps zmm12, zmm9, zmm12
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G1]
    vmulps zmm13, zmm8, zmm9
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_orbital_G2]
    vaddps zmm13, zmm13, zmm14
    vrndscaleps zmm15, zmm13, 1
    vsubps zmm15, zmm13, zmm15
    vsubps zmm15, zmm15, zmm14
    vandps zmm13, zmm15, zmm2
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_orbital_G4]
    vmulps zmm13, zmm16, zmm13
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G5]
    vsubps zmm13, zmm17, zmm13
    vmulps zmm13, zmm15, zmm13
    vandps zmm15, zmm13, zmm2
    vbroadcastss zmm18, DWORD PTR [rip+.Lskyasm2_orbital_G6]
    vmulps zmm15, zmm18, zmm15
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_orbital_G7]
    vaddps zmm15, zmm19, zmm15
    vmulps zmm15, zmm13, zmm15
    vaddps zmm8, zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G30]{1to16}
    vmulps zmm9, zmm8, zmm9
    vaddps zmm9, zmm9, zmm14
    vrndscaleps zmm8, zmm9, 1
    vsubps zmm8, zmm9, zmm8
    vsubps zmm14, zmm8, zmm14
    vandps zmm8, zmm14, zmm2
    vmulps zmm8, zmm16, zmm8
    vsubps zmm8, zmm17, zmm8
    vmulps zmm8, zmm14, zmm8
    vandps zmm2, zmm8, zmm2
    vmulps zmm2, zmm18, zmm2
    vaddps zmm2, zmm19, zmm2
    vmulps zmm2, zmm8, zmm2
    vmulps zmm8, zmm10, zmm15
    vmulps zmm19, zmm11, zmm15
    vmulps zmm15, zmm12, zmm15
    vaddps zmm8, zmm0, zmm8
    vaddps zmm19, zmm3, zmm19
    vaddps zmm15, zmm6, zmm15
    vmulps zmm6, zmm4, zmm12
    vmulps zmm3, zmm7, zmm11
    vsubps zmm3, zmm6, zmm3
    vmulps zmm7, zmm7, zmm10
    vmulps zmm12, zmm1, zmm12
    vsubps zmm12, zmm7, zmm12
    vmulps zmm11, zmm1, zmm11
    vmulps zmm10, zmm4, zmm10
    vsubps zmm10, zmm11, zmm10
    vsubps zmm2, zmm5, zmm2
    vmulps zmm3, zmm3, zmm2
    vmulps zmm12, zmm12, zmm2
    vmulps zmm2, zmm10, zmm2
    vaddps zmm3, zmm8, zmm3
    vaddps zmm12, zmm19, zmm12
    vaddps zmm2, zmm15, zmm2
    vmovaps [r8+512], zmm3
    vmovaps [r8+576], zmm12
    vmovaps [r8+640], zmm2
.Lskyasm2_orbital_orbit_spin2:
    vmovups zmm0, [r8+512]
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G53]
    vsubps zmm2, zmm0, zmm1
    vmovups zmm3, [r8+576]
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G54]
    vsubps zmm5, zmm3, zmm4
    vmovups zmm6, [r8+640]
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G55]
    vsubps zmm8, zmm6, zmm7
    vmulps zmm2, zmm2, zmm2
    vmulps zmm5, zmm5, zmm5
    vaddps zmm5, zmm2, zmm5
    vmulps zmm8, zmm8, zmm8
    vaddps zmm8, zmm5, zmm8
    vmaxps zmm8, zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G18]{1to16}
    vsqrtps zmm8, zmm8
    vdivps zmm8, zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G56]{1to16}
    vmulps zmm8, zmm8, zmm8
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G40]
    vmulps zmm8, zmm5, zmm8
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G22]
    vaddps zmm8, zmm5, zmm8
    vmulps zmm2, zmm8, zmm8
    vmulps zmm2, zmm2, zmm2
    vmulps zmm8, zmm2, zmm8
    vdivps zmm8, zmm5, zmm8
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G57]
    vmulps zmm8, zmm2, zmm8
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G3]
    vandps zmm9, zmm8, zmm2
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G42]
    vcmpps k4, zmm10, zmm9, 17
    kortestw k4, k4
    jz .Lskyasm2_orbital_orbit_spin3
    vmulps zmm9, zmm4, zmm6
    vmulps zmm10, zmm7, zmm3
    vsubps zmm10, zmm9, zmm10
    vmulps zmm9, zmm7, zmm0
    vmulps zmm11, zmm1, zmm6
    vsubps zmm11, zmm9, zmm11
    vmulps zmm9, zmm1, zmm3
    vmulps zmm12, zmm4, zmm0
    vsubps zmm12, zmm9, zmm12
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G1]
    vmulps zmm13, zmm8, zmm9
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_orbital_G2]
    vaddps zmm13, zmm13, zmm14
    vrndscaleps zmm15, zmm13, 1
    vsubps zmm15, zmm13, zmm15
    vsubps zmm15, zmm15, zmm14
    vandps zmm13, zmm15, zmm2
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_orbital_G4]
    vmulps zmm13, zmm16, zmm13
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G5]
    vsubps zmm13, zmm17, zmm13
    vmulps zmm13, zmm15, zmm13
    vandps zmm15, zmm13, zmm2
    vbroadcastss zmm18, DWORD PTR [rip+.Lskyasm2_orbital_G6]
    vmulps zmm15, zmm18, zmm15
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_orbital_G7]
    vaddps zmm15, zmm19, zmm15
    vmulps zmm15, zmm13, zmm15
    vaddps zmm8, zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G30]{1to16}
    vmulps zmm9, zmm8, zmm9
    vaddps zmm9, zmm9, zmm14
    vrndscaleps zmm8, zmm9, 1
    vsubps zmm8, zmm9, zmm8
    vsubps zmm14, zmm8, zmm14
    vandps zmm8, zmm14, zmm2
    vmulps zmm8, zmm16, zmm8
    vsubps zmm8, zmm17, zmm8
    vmulps zmm8, zmm14, zmm8
    vandps zmm2, zmm8, zmm2
    vmulps zmm2, zmm18, zmm2
    vaddps zmm2, zmm19, zmm2
    vmulps zmm2, zmm8, zmm2
    vmulps zmm8, zmm10, zmm15
    vmulps zmm19, zmm11, zmm15
    vmulps zmm15, zmm12, zmm15
    vaddps zmm8, zmm0, zmm8
    vaddps zmm19, zmm3, zmm19
    vaddps zmm15, zmm6, zmm15
    vmulps zmm6, zmm4, zmm12
    vmulps zmm3, zmm7, zmm11
    vsubps zmm3, zmm6, zmm3
    vmulps zmm7, zmm7, zmm10
    vmulps zmm12, zmm1, zmm12
    vsubps zmm12, zmm7, zmm12
    vmulps zmm11, zmm1, zmm11
    vmulps zmm10, zmm4, zmm10
    vsubps zmm10, zmm11, zmm10
    vsubps zmm2, zmm5, zmm2
    vmulps zmm3, zmm3, zmm2
    vmulps zmm12, zmm12, zmm2
    vmulps zmm2, zmm10, zmm2
    vaddps zmm3, zmm8, zmm3
    vaddps zmm12, zmm19, zmm12
    vaddps zmm2, zmm15, zmm2
    vmovaps [r8+512], zmm3
    vmovaps [r8+576], zmm12
    vmovaps [r8+640], zmm2
.Lskyasm2_orbital_orbit_spin3:
    /* Advected convection, billows, curl and filaments. */
    vmovups zmm0, [r8+512]
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G58]
    vmulps zmm2, zmm0, zmm1
    vmovups zmm3, [r8+576]
    vmulps zmm4, zmm3, zmm1
    vmovups zmm5, [r8+640]
    vmulps zmm1, zmm5, zmm1
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G59]
    vaddps zmm2, zmm2, zmm6
    vaddps zmm4, zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G60]{1to16}
    vaddps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G61]{1to16}
    vrndscaleps zmm7, zmm2, 1
    vrndscaleps zmm8, zmm4, 1
    vrndscaleps zmm9, zmm1, 1
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G62]
    vaddps zmm11, zmm7, zmm10
    vaddps zmm12, zmm8, zmm10
    vaddps zmm13, zmm9, zmm10
    vsubps zmm7, zmm2, zmm7
    vmulps zmm2, zmm7, zmm7
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_orbital_G23]
    vmulps zmm7, zmm14, zmm7
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_orbital_G24]
    vsubps zmm7, zmm15, zmm7
    vmulps zmm7, zmm2, zmm7
    vsubps zmm8, zmm4, zmm8
    vmulps zmm4, zmm8, zmm8
    vmulps zmm8, zmm14, zmm8
    vsubps zmm8, zmm15, zmm8
    vmulps zmm8, zmm4, zmm8
    vsubps zmm9, zmm1, zmm9
    vmulps zmm1, zmm9, zmm9
    vmulps zmm9, zmm14, zmm9
    vsubps zmm9, zmm15, zmm9
    vmulps zmm9, zmm1, zmm9
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G63]
    vpmulld zmm11, zmm11, zmm1
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G64]
    vpmulld zmm12, zmm12, zmm4
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G65]
    vpmulld zmm13, zmm13, zmm2
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_orbital_G66]
    vpaddd zmm11, zmm11, zmm16
    vpaddd zmm13, zmm12, zmm13
    vpaddd zmm13, zmm11, zmm13
    vpaddd zmm11, zmm13, zmm1
    vpaddd zmm12, zmm13, zmm4
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G67]
    vpaddd zmm18, zmm13, zmm17
    vpsrld zmm19, zmm13, 15
    vpsrld zmm20, zmm11, 15
    vpsrld zmm21, zmm12, 15
    vpsrld zmm22, zmm18, 15
    vpxord zmm19, zmm13, zmm19
    vpxord zmm20, zmm11, zmm20
    vpxord zmm21, zmm12, zmm21
    vpxord zmm22, zmm18, zmm22
    vbroadcastss zmm18, DWORD PTR [rip+.Lskyasm2_orbital_G68]
    vpmulld zmm19, zmm19, zmm18
    vpmulld zmm20, zmm20, zmm18
    vpmulld zmm21, zmm21, zmm18
    vpmulld zmm22, zmm22, zmm18
    vcvtdq2ps zmm19, zmm19
    vcvtdq2ps zmm20, zmm20
    vcvtdq2ps zmm21, zmm21
    vcvtdq2ps zmm22, zmm22
    vsubps zmm20, zmm20, zmm19
    vmulps zmm20, zmm20, zmm7
    vaddps zmm20, zmm19, zmm20
    vsubps zmm22, zmm22, zmm21
    vmulps zmm22, zmm22, zmm7
    vaddps zmm22, zmm21, zmm22
    vsubps zmm22, zmm22, zmm20
    vmulps zmm22, zmm22, zmm8
    vaddps zmm22, zmm20, zmm22
    vpaddd zmm20, zmm13, zmm2
    vbroadcastss zmm21, DWORD PTR [rip+.Lskyasm2_orbital_G69]
    vpaddd zmm19, zmm13, zmm21
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_orbital_G70]
    vpaddd zmm11, zmm13, zmm12
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_orbital_G71]
    vpaddd zmm13, zmm13, zmm23
    vpsrld zmm24, zmm20, 15
    vpsrld zmm25, zmm19, 15
    vpsrld zmm26, zmm11, 15
    vpsrld zmm27, zmm13, 15
    vpxord zmm24, zmm20, zmm24
    vpxord zmm25, zmm19, zmm25
    vpxord zmm26, zmm11, zmm26
    vpxord zmm27, zmm13, zmm27
    vpmulld zmm24, zmm24, zmm18
    vpmulld zmm25, zmm25, zmm18
    vpmulld zmm26, zmm26, zmm18
    vpmulld zmm27, zmm27, zmm18
    vcvtdq2ps zmm24, zmm24
    vcvtdq2ps zmm25, zmm25
    vcvtdq2ps zmm26, zmm26
    vcvtdq2ps zmm27, zmm27
    vsubps zmm25, zmm25, zmm24
    vmulps zmm25, zmm25, zmm7
    vaddps zmm25, zmm24, zmm25
    vsubps zmm27, zmm27, zmm26
    vmulps zmm7, zmm27, zmm7
    vaddps zmm7, zmm26, zmm7
    vsubps zmm7, zmm7, zmm25
    vmulps zmm8, zmm7, zmm8
    vaddps zmm8, zmm25, zmm8
    vsubps zmm8, zmm8, zmm22
    vmulps zmm9, zmm8, zmm9
    vaddps zmm9, zmm22, zmm9
    vbroadcastss zmm22, DWORD PTR [rip+.Lskyasm2_orbital_G72]
    vmulps zmm9, zmm9, zmm22
    vmulps zmm8, zmm0, DWORD PTR [rcx+12]{1to16}
    vmulps zmm25, zmm3, DWORD PTR [rcx+16]{1to16}
    vaddps zmm25, zmm8, zmm25
    vmulps zmm8, zmm5, DWORD PTR [rcx+20]{1to16}
    vaddps zmm8, zmm25, zmm8
    vmulps zmm25, zmm0, DWORD PTR [rcx+36]{1to16}
    vmulps zmm7, zmm3, DWORD PTR [rcx+40]{1to16}
    vaddps zmm7, zmm25, zmm7
    vmulps zmm25, zmm5, DWORD PTR [rcx+44]{1to16}
    vaddps zmm25, zmm7, zmm25
    vmulps zmm7, zmm0, DWORD PTR [rcx+48]{1to16}
    vmulps zmm26, zmm3, DWORD PTR [rcx+52]{1to16}
    vaddps zmm26, zmm7, zmm26
    vmulps zmm7, zmm5, DWORD PTR [rcx+56]{1to16}
    vaddps zmm7, zmm26, zmm7
    vmulps zmm7, zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G73]{1to16}
    vmulps zmm26, zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G74]{1to16}
    vaddps zmm26, zmm7, zmm26
    vmulps zmm25, zmm25, zmm6
    vmulps zmm6, zmm26, zmm6
    vmulps zmm26, zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G75]{1to16}
    vmulps zmm7, zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G76]{1to16}
    vmulps zmm27, zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G77]{1to16}
    vmulps zmm24, zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G78]{1to16}
    vaddps zmm7, zmm25, zmm7
    vaddps zmm27, zmm6, zmm27
    vaddps zmm24, zmm26, zmm24
    vrndscaleps zmm26, zmm7, 1
    vrndscaleps zmm6, zmm27, 1
    vrndscaleps zmm25, zmm24, 1
    vaddps zmm13, zmm26, zmm10
    vaddps zmm11, zmm6, zmm10
    vaddps zmm19, zmm25, zmm10
    vsubps zmm26, zmm7, zmm26
    vmulps zmm20, zmm26, zmm26
    vmulps zmm26, zmm14, zmm26
    vsubps zmm26, zmm15, zmm26
    vmulps zmm26, zmm20, zmm26
    vsubps zmm6, zmm27, zmm6
    vmulps zmm20, zmm6, zmm6
    vmulps zmm6, zmm14, zmm6
    vsubps zmm6, zmm15, zmm6
    vmulps zmm6, zmm20, zmm6
    vsubps zmm25, zmm24, zmm25
    vmulps zmm20, zmm25, zmm25
    vmulps zmm25, zmm14, zmm25
    vsubps zmm25, zmm15, zmm25
    vmulps zmm25, zmm20, zmm25
    vpmulld zmm13, zmm13, zmm1
    vpmulld zmm11, zmm11, zmm4
    vpmulld zmm19, zmm19, zmm2
    vpaddd zmm13, zmm13, zmm16
    vpaddd zmm19, zmm11, zmm19
    vpaddd zmm19, zmm13, zmm19
    vpaddd zmm13, zmm19, zmm1
    vpaddd zmm11, zmm19, zmm4
    vpaddd zmm20, zmm19, zmm17
    vpsrld zmm28, zmm19, 15
    vpsrld zmm29, zmm13, 15
    vpsrld zmm30, zmm11, 15
    vpsrld zmm31, zmm20, 15
    vpxord zmm28, zmm19, zmm28
    vpxord zmm29, zmm13, zmm29
    vpxord zmm30, zmm11, zmm30
    vpxord zmm31, zmm20, zmm31
    vpmulld zmm28, zmm28, zmm18
    vpmulld zmm29, zmm29, zmm18
    vpmulld zmm30, zmm30, zmm18
    vpmulld zmm31, zmm31, zmm18
    vcvtdq2ps zmm28, zmm28
    vcvtdq2ps zmm29, zmm29
    vcvtdq2ps zmm30, zmm30
    vcvtdq2ps zmm31, zmm31
    vsubps zmm29, zmm29, zmm28
    vmulps zmm29, zmm29, zmm26
    vaddps zmm29, zmm28, zmm29
    vsubps zmm31, zmm31, zmm30
    vmulps zmm31, zmm31, zmm26
    vaddps zmm31, zmm30, zmm31
    vsubps zmm31, zmm31, zmm29
    vmulps zmm31, zmm31, zmm6
    vaddps zmm31, zmm29, zmm31
    vpaddd zmm29, zmm19, zmm2
    vpaddd zmm30, zmm19, zmm21
    vpaddd zmm28, zmm19, zmm12
    vpaddd zmm19, zmm19, zmm23
    vpsrld zmm20, zmm29, 15
    vpsrld zmm11, zmm30, 15
    vpsrld zmm13, zmm28, 15
    vmovaps [r8+.Lskyasm2_orbital_Gspill+0], zmm8
    vpsrld zmm8, zmm19, 15
    vpxord zmm20, zmm29, zmm20
    vpxord zmm11, zmm30, zmm11
    vpxord zmm13, zmm28, zmm13
    vpxord zmm8, zmm19, zmm8
    vpmulld zmm20, zmm20, zmm18
    vpmulld zmm11, zmm11, zmm18
    vpmulld zmm13, zmm13, zmm18
    vpmulld zmm8, zmm8, zmm18
    vcvtdq2ps zmm20, zmm20
    vcvtdq2ps zmm11, zmm11
    vcvtdq2ps zmm13, zmm13
    vcvtdq2ps zmm8, zmm8
    vsubps zmm11, zmm11, zmm20
    vmulps zmm11, zmm11, zmm26
    vaddps zmm11, zmm20, zmm11
    vsubps zmm8, zmm8, zmm13
    vmulps zmm26, zmm8, zmm26
    vaddps zmm26, zmm13, zmm26
    vsubps zmm26, zmm26, zmm11
    vmulps zmm6, zmm26, zmm6
    vaddps zmm6, zmm11, zmm6
    vsubps zmm6, zmm6, zmm31
    vmulps zmm25, zmm6, zmm25
    vaddps zmm25, zmm31, zmm25
    vmulps zmm25, zmm25, zmm22
    vbroadcastss zmm31, DWORD PTR [rip+.Lskyasm2_orbital_G79]
    vmulps zmm0, zmm0, zmm31
    vmulps zmm3, zmm3, zmm31
    vmulps zmm31, zmm5, zmm31
    vmulps zmm5, zmm25, DWORD PTR [rip+.Lskyasm2_orbital_G80]{1to16}
    vaddps zmm5, zmm0, zmm5
    vaddps zmm3, zmm3, zmm9
    vaddps zmm31, zmm31, zmm25
    vrndscaleps zmm0, zmm5, 1
    vrndscaleps zmm6, zmm3, 1
    vrndscaleps zmm11, zmm31, 1
    vaddps zmm26, zmm0, zmm10
    vaddps zmm13, zmm6, zmm10
    vaddps zmm8, zmm11, zmm10
    vsubps zmm0, zmm5, zmm0
    vmulps zmm5, zmm0, zmm0
    vmulps zmm0, zmm14, zmm0
    vsubps zmm0, zmm15, zmm0
    vmulps zmm0, zmm5, zmm0
    vsubps zmm6, zmm3, zmm6
    vmulps zmm3, zmm6, zmm6
    vmulps zmm6, zmm14, zmm6
    vsubps zmm6, zmm15, zmm6
    vmulps zmm6, zmm3, zmm6
    vsubps zmm11, zmm31, zmm11
    vmulps zmm31, zmm11, zmm11
    vmulps zmm11, zmm14, zmm11
    vsubps zmm11, zmm15, zmm11
    vmulps zmm11, zmm31, zmm11
    vpmulld zmm26, zmm26, zmm1
    vpmulld zmm13, zmm13, zmm4
    vpmulld zmm8, zmm8, zmm2
    vpaddd zmm26, zmm26, zmm16
    vpaddd zmm8, zmm13, zmm8
    vpaddd zmm8, zmm26, zmm8
    vpaddd zmm26, zmm8, zmm1
    vpaddd zmm13, zmm8, zmm4
    vpaddd zmm31, zmm8, zmm17
    vpsrld zmm3, zmm8, 15
    vpsrld zmm5, zmm26, 15
    vpsrld zmm20, zmm13, 15
    vpsrld zmm19, zmm31, 15
    vpxord zmm3, zmm8, zmm3
    vpxord zmm5, zmm26, zmm5
    vpxord zmm20, zmm13, zmm20
    vpxord zmm19, zmm31, zmm19
    vpmulld zmm3, zmm3, zmm18
    vpmulld zmm5, zmm5, zmm18
    vpmulld zmm20, zmm20, zmm18
    vpmulld zmm19, zmm19, zmm18
    vcvtdq2ps zmm3, zmm3
    vcvtdq2ps zmm5, zmm5
    vcvtdq2ps zmm20, zmm20
    vcvtdq2ps zmm19, zmm19
    vsubps zmm5, zmm5, zmm3
    vmulps zmm5, zmm5, zmm0
    vaddps zmm5, zmm3, zmm5
    vsubps zmm19, zmm19, zmm20
    vmulps zmm19, zmm19, zmm0
    vaddps zmm19, zmm20, zmm19
    vsubps zmm19, zmm19, zmm5
    vmulps zmm19, zmm19, zmm6
    vaddps zmm19, zmm5, zmm19
    vpaddd zmm5, zmm8, zmm2
    vpaddd zmm20, zmm8, zmm21
    vpaddd zmm3, zmm8, zmm12
    vpaddd zmm8, zmm8, zmm23
    vpsrld zmm31, zmm5, 15
    vpsrld zmm13, zmm20, 15
    vpsrld zmm26, zmm3, 15
    vpsrld zmm28, zmm8, 15
    vpxord zmm31, zmm5, zmm31
    vpxord zmm13, zmm20, zmm13
    vpxord zmm26, zmm3, zmm26
    vpxord zmm28, zmm8, zmm28
    vpmulld zmm31, zmm31, zmm18
    vpmulld zmm13, zmm13, zmm18
    vpmulld zmm26, zmm26, zmm18
    vpmulld zmm28, zmm28, zmm18
    vcvtdq2ps zmm31, zmm31
    vcvtdq2ps zmm13, zmm13
    vcvtdq2ps zmm26, zmm26
    vcvtdq2ps zmm28, zmm28
    vsubps zmm13, zmm13, zmm31
    vmulps zmm13, zmm13, zmm0
    vaddps zmm13, zmm31, zmm13
    vsubps zmm28, zmm28, zmm26
    vmulps zmm0, zmm28, zmm0
    vaddps zmm0, zmm26, zmm0
    vsubps zmm0, zmm0, zmm13
    vmulps zmm6, zmm0, zmm6
    vaddps zmm6, zmm13, zmm6
    vsubps zmm6, zmm6, zmm19
    vmulps zmm11, zmm6, zmm11
    vaddps zmm11, zmm19, zmm11
    vmulps zmm11, zmm11, zmm22
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_orbital_G81]
    vmulps zmm7, zmm7, zmm19
    vmulps zmm27, zmm27, zmm19
    vmulps zmm19, zmm24, zmm19
    vbroadcastss zmm24, DWORD PTR [rip+.Lskyasm2_orbital_G82]
    vmulps zmm24, zmm24, zmm25
    vmulps zmm6, zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G83]{1to16}
    vaddps zmm7, zmm7, zmm11
    vaddps zmm24, zmm27, zmm24
    vaddps zmm6, zmm19, zmm6
    vrndscaleps zmm19, zmm7, 1
    vrndscaleps zmm27, zmm24, 1
    vrndscaleps zmm13, zmm6, 1
    vaddps zmm0, zmm19, zmm10
    vaddps zmm26, zmm27, zmm10
    vaddps zmm10, zmm13, zmm10
    vsubps zmm19, zmm7, zmm19
    vmulps zmm7, zmm19, zmm19
    vmulps zmm19, zmm14, zmm19
    vsubps zmm19, zmm15, zmm19
    vmulps zmm19, zmm7, zmm19
    vsubps zmm27, zmm24, zmm27
    vmulps zmm24, zmm27, zmm27
    vmulps zmm27, zmm14, zmm27
    vsubps zmm27, zmm15, zmm27
    vmulps zmm27, zmm24, zmm27
    vsubps zmm13, zmm6, zmm13
    vmulps zmm6, zmm13, zmm13
    vmulps zmm13, zmm14, zmm13
    vsubps zmm13, zmm15, zmm13
    vmulps zmm13, zmm6, zmm13
    vpmulld zmm0, zmm0, zmm1
    vpmulld zmm26, zmm26, zmm4
    vpmulld zmm10, zmm10, zmm2
    vpaddd zmm16, zmm0, zmm16
    vpaddd zmm10, zmm26, zmm10
    vpaddd zmm10, zmm16, zmm10
    vpaddd zmm1, zmm10, zmm1
    vpaddd zmm4, zmm10, zmm4
    vpaddd zmm17, zmm10, zmm17
    vpsrld zmm16, zmm10, 15
    vpsrld zmm26, zmm1, 15
    vpsrld zmm0, zmm4, 15
    vpsrld zmm6, zmm17, 15
    vpxord zmm16, zmm10, zmm16
    vpxord zmm26, zmm1, zmm26
    vpxord zmm0, zmm4, zmm0
    vpxord zmm6, zmm17, zmm6
    vpmulld zmm16, zmm16, zmm18
    vpmulld zmm26, zmm26, zmm18
    vpmulld zmm0, zmm0, zmm18
    vpmulld zmm6, zmm6, zmm18
    vcvtdq2ps zmm16, zmm16
    vcvtdq2ps zmm26, zmm26
    vcvtdq2ps zmm0, zmm0
    vcvtdq2ps zmm6, zmm6
    vsubps zmm26, zmm26, zmm16
    vmulps zmm26, zmm26, zmm19
    vaddps zmm26, zmm16, zmm26
    vsubps zmm6, zmm6, zmm0
    vmulps zmm6, zmm6, zmm19
    vaddps zmm6, zmm0, zmm6
    vsubps zmm6, zmm6, zmm26
    vmulps zmm6, zmm6, zmm27
    vaddps zmm6, zmm26, zmm6
    vpaddd zmm2, zmm10, zmm2
    vpaddd zmm21, zmm10, zmm21
    vpaddd zmm12, zmm10, zmm12
    vpaddd zmm23, zmm10, zmm23
    vpsrld zmm10, zmm2, 15
    vpsrld zmm26, zmm21, 15
    vpsrld zmm0, zmm12, 15
    vpsrld zmm16, zmm23, 15
    vpxord zmm10, zmm2, zmm10
    vpxord zmm26, zmm21, zmm26
    vpxord zmm0, zmm12, zmm0
    vpxord zmm16, zmm23, zmm16
    vpmulld zmm10, zmm10, zmm18
    vpmulld zmm26, zmm26, zmm18
    vpmulld zmm0, zmm0, zmm18
    vpmulld zmm18, zmm16, zmm18
    vcvtdq2ps zmm10, zmm10
    vcvtdq2ps zmm26, zmm26
    vcvtdq2ps zmm0, zmm0
    vcvtdq2ps zmm18, zmm18
    vsubps zmm26, zmm26, zmm10
    vmulps zmm26, zmm26, zmm19
    vaddps zmm26, zmm10, zmm26
    vsubps zmm18, zmm18, zmm0
    vmulps zmm19, zmm18, zmm19
    vaddps zmm19, zmm0, zmm19
    vsubps zmm19, zmm19, zmm26
    vmulps zmm27, zmm19, zmm27
    vaddps zmm27, zmm26, zmm27
    vsubps zmm27, zmm27, zmm6
    vmulps zmm13, zmm27, zmm13
    vaddps zmm13, zmm6, zmm13
    vmulps zmm22, zmm13, zmm22
    /* Cloud belts and the anisotropic eye of the storm. */
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_orbital_G84]
    vmulps zmm9, zmm13, zmm9
    vmovaps zmm13, [r8+.Lskyasm2_orbital_Gspill+0]
    vaddps zmm9, zmm13, zmm9
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_orbital_G85]
    vmulps zmm13, zmm13, zmm25
    vaddps zmm13, zmm9, zmm13
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G86]
    vmulps zmm9, zmm9, zmm11
    vaddps zmm9, zmm13, zmm9
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_orbital_G87]
    vmulps zmm13, zmm13, zmm22
    vaddps zmm13, zmm9, zmm13
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G88]
    vmulps zmm9, zmm9, zmm13
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G1]
    vmulps zmm9, zmm9, zmm6
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_orbital_G2]
    vaddps zmm9, zmm9, zmm27
    vrndscaleps zmm26, zmm9, 1
    vsubps zmm26, zmm9, zmm26
    vsubps zmm26, zmm26, zmm27
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G3]
    vandps zmm19, zmm26, zmm9
    vbroadcastss zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G4]
    vmulps zmm19, zmm0, zmm19
    vbroadcastss zmm18, DWORD PTR [rip+.Lskyasm2_orbital_G5]
    vsubps zmm19, zmm18, zmm19
    vmulps zmm19, zmm26, zmm19
    vandps zmm26, zmm19, zmm9
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G6]
    vmulps zmm26, zmm10, zmm26
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_orbital_G7]
    vaddps zmm26, zmm16, zmm26
    vmulps zmm26, zmm19, zmm26
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_orbital_G89]
    vmulps zmm26, zmm19, zmm26
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_orbital_G90]
    vmulps zmm23, zmm23, zmm13
    vmulps zmm23, zmm23, zmm6
    vaddps zmm23, zmm23, zmm27
    vrndscaleps zmm12, zmm23, 1
    vsubps zmm12, zmm23, zmm12
    vsubps zmm12, zmm12, zmm27
    vandps zmm23, zmm12, zmm9
    vmulps zmm23, zmm0, zmm23
    vsubps zmm23, zmm18, zmm23
    vmulps zmm23, zmm12, zmm23
    vandps zmm12, zmm23, zmm9
    vmulps zmm12, zmm10, zmm12
    vaddps zmm12, zmm16, zmm12
    vmulps zmm12, zmm23, zmm12
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_orbital_G91]
    vmulps zmm12, zmm23, zmm12
    vaddps zmm12, zmm26, zmm12
    vbroadcastss zmm26, DWORD PTR [rip+.Lskyasm2_orbital_G92]
    vmulps zmm26, zmm26, zmm13
    vmulps zmm26, zmm26, zmm6
    vaddps zmm26, zmm26, zmm27
    vrndscaleps zmm23, zmm26, 1
    vsubps zmm23, zmm26, zmm23
    vsubps zmm23, zmm23, zmm27
    vandps zmm26, zmm23, zmm9
    vmulps zmm26, zmm0, zmm26
    vsubps zmm26, zmm18, zmm26
    vmulps zmm26, zmm23, zmm26
    vandps zmm23, zmm26, zmm9
    vmulps zmm23, zmm10, zmm23
    vaddps zmm23, zmm16, zmm23
    vmulps zmm23, zmm26, zmm23
    vbroadcastss zmm26, DWORD PTR [rip+.Lskyasm2_orbital_G93]
    vmulps zmm23, zmm26, zmm23
    vaddps zmm23, zmm12, zmm23
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_orbital_G94]
    vmulps zmm12, zmm12, zmm13
    vmulps zmm12, zmm12, zmm6
    vaddps zmm12, zmm12, zmm27
    vrndscaleps zmm21, zmm12, 1
    vsubps zmm21, zmm12, zmm21
    vsubps zmm21, zmm21, zmm27
    vandps zmm12, zmm21, zmm9
    vmulps zmm12, zmm0, zmm12
    vsubps zmm12, zmm18, zmm12
    vmulps zmm12, zmm21, zmm12
    vandps zmm21, zmm12, zmm9
    vmulps zmm21, zmm10, zmm21
    vaddps zmm21, zmm16, zmm21
    vmulps zmm21, zmm12, zmm21
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_orbital_G95]
    vmulps zmm21, zmm12, zmm21
    vaddps zmm21, zmm23, zmm21
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_orbital_G96]
    vmulps zmm23, zmm23, zmm25
    vaddps zmm23, zmm21, zmm23
    vbroadcastss zmm21, DWORD PTR [rip+.Lskyasm2_orbital_G97]
    vmulps zmm21, zmm21, zmm11
    vaddps zmm21, zmm23, zmm21
    vmulps zmm26, zmm26, zmm22
    vaddps zmm26, zmm21, zmm26
    vsubps zmm21, zmm26, DWORD PTR [rip+.Lskyasm2_orbital_G98]{1to16}
    vmulps zmm21, zmm21, DWORD PTR [rip+.Lskyasm2_orbital_G99]{1to16}
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_orbital_G18]
    vmaxps zmm21, zmm21, zmm23
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_orbital_G22]
    vminps zmm21, zmm21, zmm12
    vmulps zmm2, zmm21, zmm21
    vmulps zmm21, zmm14, zmm21
    vsubps zmm21, zmm15, zmm21
    vmulps zmm21, zmm2, zmm21
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G100]
    vaddps zmm2, zmm2, zmm26
    vmaxps zmm2, zmm2, zmm23
    vminps zmm2, zmm2, zmm12
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G103]
    vmulps zmm21, zmm17, zmm21
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G101]
    vaddps zmm21, zmm17, zmm21
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G104]
    vmulps zmm17, zmm17, zmm22
    vaddps zmm17, zmm21, zmm17
    vbroadcastss zmm21, DWORD PTR [rip+.Lskyasm2_orbital_G105]
    vmulps zmm21, zmm21, zmm11
    vaddps zmm21, zmm17, zmm21
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G112]
    vmulps zmm17, zmm17, zmm2
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G113]
    vmulps zmm4, zmm4, zmm2
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G114]
    vmulps zmm1, zmm1, zmm2
    vbroadcastss zmm24, DWORD PTR [rip+.Lskyasm2_orbital_G106]
    vaddps zmm17, zmm24, zmm17
    vbroadcastss zmm24, DWORD PTR [rip+.Lskyasm2_orbital_G107]
    vaddps zmm4, zmm24, zmm4
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G108]
    vaddps zmm1, zmm7, zmm1
    vsubps zmm26, zmm26, DWORD PTR [rip+.Lskyasm2_orbital_G117]{1to16}
    vmulps zmm26, zmm26, DWORD PTR [rip+.Lskyasm2_orbital_G118]{1to16}
    vmaxps zmm26, zmm26, zmm23
    vminps zmm26, zmm26, zmm12
    vmulps zmm7, zmm26, zmm26
    vmulps zmm26, zmm14, zmm26
    vsubps zmm26, zmm15, zmm26
    vmulps zmm26, zmm7, zmm26
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G119]
    vmulps zmm26, zmm7, zmm26
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G115]
    vsubps zmm7, zmm7, zmm17
    vbroadcastss zmm28, DWORD PTR [rip+.Lskyasm2_orbital_G116]
    vsubps zmm28, zmm28, zmm4
    vbroadcastss zmm31, DWORD PTR [rip+.Lskyasm2_orbital_G109]
    vsubps zmm31, zmm31, zmm1
    vmulps zmm7, zmm7, zmm26
    vmulps zmm28, zmm28, zmm26
    vmulps zmm26, zmm31, zmm26
    vaddps zmm7, zmm17, zmm7
    vaddps zmm28, zmm4, zmm28
    vaddps zmm26, zmm1, zmm26
    vandps zmm13, zmm13, zmm9
    vsubps zmm13, zmm13, DWORD PTR [rip+.Lskyasm2_orbital_G123]{1to16}
    vmulps zmm13, zmm13, DWORD PTR [rip+.Lskyasm2_orbital_G124]{1to16}
    vmaxps zmm13, zmm13, zmm23
    vminps zmm13, zmm13, zmm12
    vmulps zmm1, zmm13, zmm13
    vmulps zmm13, zmm14, zmm13
    vsubps zmm13, zmm15, zmm13
    vmulps zmm13, zmm1, zmm13
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G125]
    vmulps zmm13, zmm1, zmm13
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G120]
    vsubps zmm1, zmm1, zmm7
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G121]
    vsubps zmm4, zmm4, zmm28
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G122]
    vsubps zmm17, zmm17, zmm26
    vmulps zmm1, zmm1, zmm13
    vmulps zmm4, zmm4, zmm13
    vmulps zmm13, zmm17, zmm13
    vaddps zmm1, zmm7, zmm1
    vaddps zmm4, zmm28, zmm4
    vaddps zmm13, zmm26, zmm13
    vmovaps [r8+704], zmm1
    vmovaps [r8+768], zmm4
    vmovaps [r8+832], zmm13
    vmovaps [r8+896], zmm21
    vmovaps [r8+960], zmm2
    vmovaps [r8+1024], zmm23
    vmovaps [r8+1088], zmm23
    vmovaps [r8+1152], zmm23
    kortestw k5, k5
    jz .Lskyasm2_orbital_orbit_column_end
    vbroadcastss zmm26, DWORD PTR [rip+.Lskyasm2_orbital_G126]
    vmulps zmm26, zmm26, zmm25
    vbroadcastss zmm28, DWORD PTR [rip+.Lskyasm2_orbital_G127]
    vmulps zmm28, zmm28, zmm11
    vaddps zmm28, zmm26, zmm28
    vbroadcastss zmm26, DWORD PTR [rip+.Lskyasm2_orbital_G128]
    vmulps zmm26, zmm26, zmm22
    vaddps zmm26, zmm28, zmm26
    vmovups zmm28, [r8+256]
    vmulps zmm26, zmm28, zmm26
    vmovups zmm7, [r8+192]
    vaddps zmm26, zmm7, zmm26
    vsubps zmm17, zmm26, DWORD PTR [rip+.Lskyasm2_orbital_G129]{1to16}
    vmulps zmm17, zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G130]{1to16}
    vmaxps zmm17, zmm17, zmm23
    vminps zmm17, zmm17, zmm12
    vmulps zmm31, zmm17, zmm17
    vmulps zmm17, zmm14, zmm17
    vsubps zmm17, zmm15, zmm17
    vmulps zmm17, zmm31, zmm17
    vmulps zmm17, zmm28, zmm17
    vsubps zmm31, zmm26, DWORD PTR [rip+.Lskyasm2_orbital_G131]{1to16}
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G132]
    vmulps zmm31, zmm8, zmm31
    vmulps zmm31, zmm31, zmm31
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G40]
    vmulps zmm31, zmm8, zmm31
    vaddps zmm31, zmm12, zmm31
    vmulps zmm3, zmm31, zmm31
    vmulps zmm3, zmm3, zmm3
    vmulps zmm31, zmm3, zmm31
    vdivps zmm31, zmm12, zmm31
    vmulps zmm31, zmm31, zmm28
    vsubps zmm3, zmm26, DWORD PTR [rip+.Lskyasm2_orbital_G133]{1to16}
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_orbital_G134]
    vmulps zmm3, zmm20, zmm3
    vmulps zmm3, zmm3, zmm3
    vmulps zmm3, zmm8, zmm3
    vaddps zmm3, zmm12, zmm3
    vmulps zmm8, zmm3, zmm3
    vmulps zmm8, zmm8, zmm8
    vmulps zmm3, zmm8, zmm3
    vdivps zmm3, zmm12, zmm3
    vmulps zmm3, zmm3, zmm17
    vsubps zmm7, zmm7, zmm26
    vmulps zmm7, zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G135]{1to16}
    vaddps zmm7, zmm26, zmm7
    vsubps zmm7, zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G136]{1to16}
    vmulps zmm7, zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G137]{1to16}
    vmaxps zmm7, zmm7, zmm23
    vminps zmm7, zmm7, zmm12
    vmulps zmm8, zmm7, zmm7
    vmulps zmm7, zmm14, zmm7
    vsubps zmm7, zmm15, zmm7
    vmulps zmm7, zmm8, zmm7
    vmulps zmm7, zmm7, zmm17
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G138]
    vmulps zmm26, zmm8, zmm26
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G139]
    vmulps zmm8, zmm8, zmm25
    vaddps zmm8, zmm26, zmm8
    vaddps zmm8, zmm8, zmm11
    vmulps zmm6, zmm8, zmm6
    vaddps zmm6, zmm6, zmm27
    vrndscaleps zmm8, zmm6, 1
    vsubps zmm8, zmm6, zmm8
    vsubps zmm27, zmm8, zmm27
    vandps zmm8, zmm27, zmm9
    vmulps zmm8, zmm0, zmm8
    vsubps zmm8, zmm18, zmm8
    vmulps zmm8, zmm27, zmm8
    vandps zmm9, zmm8, zmm9
    vmulps zmm9, zmm10, zmm9
    vaddps zmm9, zmm16, zmm9
    vmulps zmm9, zmm8, zmm9
    vmulps zmm9, zmm28, zmm9
    vbroadcastss zmm28, DWORD PTR [rip+.Lskyasm2_orbital_G140]
    vmulps zmm28, zmm28, zmm11
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G141]
    vaddps zmm28, zmm8, zmm28
    vsubps zmm28, zmm28, zmm21
    vmulps zmm28, zmm28, zmm31
    vaddps zmm28, zmm21, zmm28
    vbroadcastss zmm21, DWORD PTR [rip+.Lskyasm2_orbital_G142]
    vmulps zmm21, zmm21, zmm3
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G143]
    vaddps zmm21, zmm8, zmm21
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G144]
    vmulps zmm8, zmm8, zmm7
    vsubps zmm8, zmm21, zmm8
    vbroadcastss zmm21, DWORD PTR [rip+.Lskyasm2_orbital_G145]
    vmulps zmm21, zmm21, zmm22
    vaddps zmm21, zmm8, zmm21
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G146]
    vmulps zmm8, zmm8, zmm9
    vaddps zmm8, zmm21, zmm8
    vbroadcastss zmm21, DWORD PTR [rip+.Lskyasm2_orbital_G147]
    vmulps zmm11, zmm21, zmm11
    vaddps zmm11, zmm8, zmm11
    vsubps zmm11, zmm11, zmm28
    vmulps zmm11, zmm11, zmm17
    vaddps zmm11, zmm28, zmm11
    vmovaps [r8+896], zmm11
    vmovaps [r8+960], zmm2
    vmovaps [r8+1024], zmm7
    vmovaps [r8+1088], zmm31
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G148]
    vmulps zmm3, zmm2, zmm3
    vmulps zmm19, zmm19, zmm17
    vaddps zmm19, zmm3, zmm19
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G149]
    vmulps zmm3, zmm3, zmm31
    vaddps zmm3, zmm19, zmm3
    vmovaps [r8+1152], zmm3
    /* Cloud colours and the red vortex. */
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G150]
    vsubps zmm3, zmm3, zmm1
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_orbital_G151]
    vsubps zmm19, zmm19, zmm4
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G152]
    vsubps zmm2, zmm2, zmm13
    vmulps zmm3, zmm3, zmm31
    vmulps zmm19, zmm19, zmm31
    vmulps zmm31, zmm2, zmm31
    vaddps zmm3, zmm1, zmm3
    vaddps zmm19, zmm4, zmm19
    vaddps zmm31, zmm13, zmm31
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_orbital_G158]
    vmulps zmm9, zmm13, zmm9
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_orbital_G159]
    vaddps zmm9, zmm13, zmm9
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_orbital_G160]
    vmulps zmm25, zmm13, zmm25
    vaddps zmm25, zmm9, zmm25
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G161]
    vmulps zmm22, zmm9, zmm22
    vaddps zmm22, zmm25, zmm22
    vmaxps zmm23, zmm22, zmm23
    vminps zmm12, zmm23, zmm12
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_orbital_G162]
    vmulps zmm23, zmm23, zmm12
    vbroadcastss zmm22, DWORD PTR [rip+.Lskyasm2_orbital_G163]
    vmulps zmm22, zmm22, zmm12
    vbroadcastss zmm25, DWORD PTR [rip+.Lskyasm2_orbital_G164]
    vmulps zmm12, zmm25, zmm12
    vbroadcastss zmm25, DWORD PTR [rip+.Lskyasm2_orbital_G153]
    vaddps zmm23, zmm25, zmm23
    vaddps zmm22, zmm24, zmm22
    vbroadcastss zmm24, DWORD PTR [rip+.Lskyasm2_orbital_G154]
    vaddps zmm12, zmm24, zmm12
    vmulps zmm7, zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G168]{1to16}
    vbroadcastss zmm24, DWORD PTR [rip+.Lskyasm2_orbital_G165]
    vsubps zmm24, zmm24, zmm23
    vbroadcastss zmm25, DWORD PTR [rip+.Lskyasm2_orbital_G166]
    vsubps zmm25, zmm25, zmm22
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G167]
    vsubps zmm9, zmm9, zmm12
    vmulps zmm24, zmm24, zmm7
    vmulps zmm25, zmm25, zmm7
    vmulps zmm7, zmm9, zmm7
    vaddps zmm24, zmm23, zmm24
    vaddps zmm25, zmm22, zmm25
    vaddps zmm7, zmm12, zmm7
    vsubps zmm24, zmm24, zmm3
    vsubps zmm25, zmm25, zmm19
    vsubps zmm7, zmm7, zmm31
    vmulps zmm24, zmm24, zmm17
    vmulps zmm25, zmm25, zmm17
    vmulps zmm17, zmm7, zmm17
    vaddps zmm24, zmm3, zmm24
    vaddps zmm25, zmm19, zmm25
    vaddps zmm17, zmm31, zmm17
    vmovaps [r8+704], zmm24
    vmovaps [r8+768], zmm25
    vmovaps [r8+832], zmm17
.Lskyasm2_orbital_orbit_column_end:
    ret
.p2align 5
.type .Lskyasm2_orbital_giant_column16,@function
.Lskyasm2_orbital_giant_column16:
    test rdx, rdx
    jz .Lskyasm2_orbital_giant_column_done
    push rbp
    mov rbp, rsp
    and rsp, -64
    sub rsp, .Lskyasm2_orbital_Gframe
    mov r8, rsp
.p2align 5
.Lskyasm2_orbital_giant_column_packet:
    vmovups zmm0, [rdi+0]
    vmovaps [r8+0], zmm0
    vmovups zmm0, [rdi+64]
    vmovaps [r8+64], zmm0
    vmovups zmm0, [rdi+128]
    vmovaps [r8+128], zmm0
    call .Lskyasm2_orbital_giant_column
    vmovups zmm0, [r8+704]
    vmovups [rsi+0], zmm0
    vmovups zmm0, [r8+768]
    vmovups [rsi+64], zmm0
    vmovups zmm0, [r8+832]
    vmovups [rsi+128], zmm0
    vmovups zmm0, [r8+320]
    vmovups [rsi+192], zmm0
    vmovups zmm0, [r8+384]
    vmovups [rsi+256], zmm0
    vmovups zmm0, [r8+448]
    vmovups [rsi+320], zmm0
    vmovups zmm0, [r8+896]
    vmovups [rsi+384], zmm0
    vmovups zmm0, [r8+960]
    vmovups [rsi+448], zmm0
    vmovups zmm0, [r8+1024]
    vmovups [rsi+512], zmm0
    vmovups zmm0, [r8+1088]
    vmovups [rsi+576], zmm0
    vmovups zmm0, [r8+1152]
    vmovups [rsi+640], zmm0
    add rdi, 192
    add rsi, 704
    dec rdx
    jnz .Lskyasm2_orbital_giant_column_packet
    mov rsp, rbp
    pop rbp
    vzeroupper
.Lskyasm2_orbital_giant_column_done:
    ret
.size .Lskyasm2_orbital_giant_column16,.-.Lskyasm2_orbital_giant_column16
.p2align 5
.type .Lskyasm2_orbital_giant16,@function
.Lskyasm2_orbital_giant16:
    test rdx, rdx
    jz .Lskyasm2_orbital_giant_done
    push rbp
    mov rbp, rsp
    and rsp, -64
    sub rsp, .Lskyasm2_orbital_Gframe
    mov r8, rsp
.p2align 5
.Lskyasm2_orbital_giant_packet:
    /* Aurelia::trace. Intersection with the atmosphere and pressure floor. */
    vbroadcastss zmm0, DWORD PTR [rcx+0]
    vmovups zmm1, [rdi+0]
    vmulps zmm2, zmm0, zmm1
    vbroadcastss zmm3, DWORD PTR [rcx+4]
    vmovups zmm4, [rdi+64]
    vmulps zmm5, zmm3, zmm4
    vaddps zmm5, zmm2, zmm5
    vbroadcastss zmm2, DWORD PTR [rcx+8]
    vmovups zmm6, [rdi+128]
    vmulps zmm7, zmm2, zmm6
    vaddps zmm7, zmm5, zmm7
    vxorps zmm7, zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G17]{1to16}
    vmulps zmm5, zmm1, zmm7
    vmulps zmm8, zmm4, zmm7
    vmulps zmm9, zmm6, zmm7
    vaddps zmm5, zmm0, zmm5
    vaddps zmm8, zmm3, zmm8
    vaddps zmm9, zmm2, zmm9
    vmulps zmm5, zmm5, zmm5
    vmulps zmm8, zmm8, zmm8
    vaddps zmm8, zmm5, zmm8
    vmulps zmm9, zmm9, zmm9
    vaddps zmm9, zmm8, zmm9
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G169]
    vsubps zmm8, zmm8, zmm9
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G18]
    vmaxps zmm8, zmm8, zmm5
    vsqrtps zmm8, zmm8
    vsubps zmm10, zmm7, zmm8
    vmaxps zmm10, zmm5, zmm10
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G170]
    vsubps zmm9, zmm11, zmm9
    vmaxps zmm11, zmm9, zmm5
    vsqrtps zmm11, zmm11
    vsubps zmm11, zmm7, zmm11
    vcmpps k1, zmm5, zmm9, 17
    vcmpps k4, zmm5, zmm7, 17
    kandw k1, k1, k4
    vaddps zmm8, zmm7, zmm8
    vblendmps zmm8{k1}, zmm8, zmm11
    vmovups zmm7, [rdi+448]
    vminps zmm8, zmm8, zmm7
    vcmpps k4, zmm11, zmm7, 17
    kandw k1, k1, k4
    vcmpps k2, zmm10, zmm8, 17
    kortestw k2, k2
    jz .Lskyasm2_orbital_giant_miss
    vmulps zmm11, zmm1, zmm10
    vmulps zmm9, zmm4, zmm10
    vmulps zmm12, zmm6, zmm10
    vaddps zmm11, zmm0, zmm11
    vaddps zmm9, zmm3, zmm9
    vaddps zmm12, zmm2, zmm12
    vmulps zmm2, zmm11, zmm11
    vmulps zmm3, zmm9, zmm9
    vaddps zmm3, zmm2, zmm3
    vmulps zmm2, zmm12, zmm12
    vaddps zmm2, zmm3, zmm2
    vmaxps zmm2, zmm2, zmm5
    vsqrtps zmm2, zmm2
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G22]
    vdivps zmm2, zmm3, zmm2
    vmulps zmm11, zmm11, zmm2
    vmulps zmm9, zmm9, zmm2
    vmulps zmm2, zmm12, zmm2
    vbroadcastss zmm12, DWORD PTR [rcx+24]
    vmulps zmm1, zmm1, zmm12
    vbroadcastss zmm0, DWORD PTR [rcx+28]
    vmulps zmm4, zmm4, zmm0
    vaddps zmm4, zmm1, zmm4
    vbroadcastss zmm1, DWORD PTR [rcx+32]
    vmulps zmm6, zmm6, zmm1
    vaddps zmm6, zmm4, zmm6
    vminps zmm6, zmm6, zmm3
    vmulps zmm12, zmm11, zmm12
    vmulps zmm0, zmm9, zmm0
    vaddps zmm0, zmm12, zmm0
    vmulps zmm1, zmm2, zmm1
    vaddps zmm1, zmm0, zmm1
    vsubps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G171]{1to16}
    vmulps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G172]{1to16}
    vmaxps zmm1, zmm1, zmm5
    vminps zmm1, zmm1, zmm3
    vmulps zmm0, zmm1, zmm1
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G23]
    vmulps zmm1, zmm2, zmm1
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G24]
    vsubps zmm1, zmm2, zmm1
    vmulps zmm1, zmm0, zmm1
    vmovaps [r8+1216], zmm1
    vmovaps [r8+1280], zmm6
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G173]
    vsubps zmm6, zmm1, zmm6
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G128]
    vdivps zmm6, zmm1, zmm6
    vmovaps [r8+1344], zmm6
    vmovaps [r8+1408], zmm10
    vmovaps [r8+1472], zmm8
    vmovaps [r8+1536], zmm7
    vmovaps [r8+1600], zmm5
    vmovaps [r8+1664], zmm5
    vmovaps [r8+1728], zmm5
    vmovaps zmm3{k2}{z}, zmm3
    vmovaps [r8+1792], zmm3
    vmovaps [r8+1856], zmm5
    mov eax, 42
.p2align 5
.Lskyasm2_orbital_giant_march:
    /* k1 = opaque floor, k2 = live lanes, k3 = cloudy lanes. */
    vbroadcastss zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G87]
    vcmpps k2, zmm0, [r8+1792], 17
    vmovups zmm0, [r8+1408]
    vcmpps k4, zmm0, [r8+1472], 17
    kandw k2, k2, k4
    kortestw k2, k2
    jz .Lskyasm2_orbital_giant_finish
    vmovups zmm1, [rdi+0]
    vmulps zmm1, zmm1, zmm0
    vmovups zmm2, [rdi+64]
    vmulps zmm2, zmm2, zmm0
    vmovups zmm3, [rdi+128]
    vmulps zmm3, zmm3, zmm0
    vbroadcastss zmm4, DWORD PTR [rcx+0]
    vaddps zmm1, zmm4, zmm1
    vbroadcastss zmm4, DWORD PTR [rcx+4]
    vaddps zmm2, zmm4, zmm2
    vbroadcastss zmm4, DWORD PTR [rcx+8]
    vaddps zmm3, zmm4, zmm3
    vmulps zmm4, zmm1, zmm1
    vmulps zmm5, zmm2, zmm2
    vaddps zmm5, zmm4, zmm5
    vmulps zmm4, zmm3, zmm3
    vaddps zmm4, zmm5, zmm4
    vmaxps zmm4, zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G18]{1to16}
    vsqrtps zmm4, zmm4
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G22]
    vdivps zmm5, zmm5, zmm4
    vmulps zmm6, zmm1, zmm5
    vmulps zmm7, zmm2, zmm5
    vmulps zmm5, zmm3, zmm5
    vmovaps [r8+1920], zmm1
    vmovaps [r8+1984], zmm2
    vmovaps [r8+2048], zmm3
    vmovaps [r8+0], zmm6
    vmovaps [r8+64], zmm7
    vmovaps [r8+128], zmm5
    vsubps zmm4, zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G4]{1to16}
    vmovaps [r8+2112], zmm4
    vmulps zmm6, zmm6, DWORD PTR [rcx+24]{1to16}
    vmulps zmm7, zmm7, DWORD PTR [rcx+28]{1to16}
    vaddps zmm7, zmm6, zmm7
    vmulps zmm5, zmm5, DWORD PTR [rcx+32]{1to16}
    vaddps zmm5, zmm7, zmm5
    vmovaps [r8+2176], zmm5
    vmulps zmm0, zmm0, [rdi+192]
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G174]
    vmaxps zmm0, zmm5, zmm0
    vmovaps [r8+2240], zmm0
    call .Lskyasm2_orbital_giant_column
    /* Aurelia::field for the eye. Always evaluate the two large octave layers. */
    vbroadcastss zmm0, DWORD PTR [rcx+60]
    vmulps zmm0, zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G175]{1to16}
    vmovups zmm1, [r8+2112]
    vmulps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G176]{1to16}
    vaddps zmm1, zmm0, zmm1
    vmovups zmm0, [r8+320]
    vmulps zmm0, zmm0, zmm1
    vmovups zmm2, [r8+384]
    vmulps zmm2, zmm2, zmm1
    vmovups zmm3, [r8+448]
    vmulps zmm1, zmm3, zmm1
    vmovups zmm3, [r8+1920]
    vaddps zmm0, zmm3, zmm0
    vmovups zmm3, [r8+1984]
    vaddps zmm2, zmm3, zmm2
    vmovups zmm3, [r8+2048]
    vaddps zmm1, zmm3, zmm1
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G177]
    vmulps zmm4, zmm0, zmm3
    vmulps zmm5, zmm2, zmm3
    vmulps zmm3, zmm1, zmm3
    vaddps zmm6, zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G178]{1to16}
    vaddps zmm7, zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G179]{1to16}
    vaddps zmm8, zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G180]{1to16}
    vrndscaleps zmm9, zmm6, 1
    vrndscaleps zmm10, zmm7, 1
    vrndscaleps zmm11, zmm8, 1
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_orbital_G62]
    vaddps zmm13, zmm9, zmm12
    vaddps zmm14, zmm10, zmm12
    vaddps zmm15, zmm11, zmm12
    vsubps zmm9, zmm6, zmm9
    vmulps zmm6, zmm9, zmm9
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_orbital_G23]
    vmulps zmm9, zmm16, zmm9
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G24]
    vsubps zmm9, zmm17, zmm9
    vmulps zmm9, zmm6, zmm9
    vsubps zmm10, zmm7, zmm10
    vmulps zmm7, zmm10, zmm10
    vmulps zmm10, zmm16, zmm10
    vsubps zmm10, zmm17, zmm10
    vmulps zmm10, zmm7, zmm10
    vsubps zmm11, zmm8, zmm11
    vmulps zmm8, zmm11, zmm11
    vmulps zmm11, zmm16, zmm11
    vsubps zmm11, zmm17, zmm11
    vmulps zmm11, zmm8, zmm11
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G63]
    vpmulld zmm13, zmm13, zmm8
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G64]
    vpmulld zmm14, zmm14, zmm7
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G65]
    vpmulld zmm15, zmm15, zmm6
    vbroadcastss zmm18, DWORD PTR [rip+.Lskyasm2_orbital_G66]
    vpaddd zmm13, zmm13, zmm18
    vpaddd zmm15, zmm14, zmm15
    vpaddd zmm15, zmm13, zmm15
    vpaddd zmm13, zmm15, zmm8
    vpaddd zmm14, zmm15, zmm7
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_orbital_G67]
    vpaddd zmm20, zmm15, zmm19
    vpsrld zmm21, zmm15, 15
    vpsrld zmm22, zmm13, 15
    vpsrld zmm23, zmm14, 15
    vpsrld zmm24, zmm20, 15
    vpxord zmm21, zmm15, zmm21
    vpxord zmm22, zmm13, zmm22
    vpxord zmm23, zmm14, zmm23
    vpxord zmm24, zmm20, zmm24
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_orbital_G68]
    vpmulld zmm21, zmm21, zmm20
    vpmulld zmm22, zmm22, zmm20
    vpmulld zmm23, zmm23, zmm20
    vpmulld zmm24, zmm24, zmm20
    vcvtdq2ps zmm21, zmm21
    vcvtdq2ps zmm22, zmm22
    vcvtdq2ps zmm23, zmm23
    vcvtdq2ps zmm24, zmm24
    vsubps zmm22, zmm22, zmm21
    vmulps zmm22, zmm22, zmm9
    vaddps zmm22, zmm21, zmm22
    vsubps zmm24, zmm24, zmm23
    vmulps zmm24, zmm24, zmm9
    vaddps zmm24, zmm23, zmm24
    vsubps zmm24, zmm24, zmm22
    vmulps zmm24, zmm24, zmm10
    vaddps zmm24, zmm22, zmm24
    vpaddd zmm22, zmm15, zmm6
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_orbital_G69]
    vpaddd zmm21, zmm15, zmm23
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_orbital_G70]
    vpaddd zmm13, zmm15, zmm14
    vbroadcastss zmm25, DWORD PTR [rip+.Lskyasm2_orbital_G71]
    vpaddd zmm15, zmm15, zmm25
    vpsrld zmm26, zmm22, 15
    vpsrld zmm27, zmm21, 15
    vpsrld zmm28, zmm13, 15
    vpsrld zmm29, zmm15, 15
    vpxord zmm26, zmm22, zmm26
    vpxord zmm27, zmm21, zmm27
    vpxord zmm28, zmm13, zmm28
    vpxord zmm29, zmm15, zmm29
    vpmulld zmm26, zmm26, zmm20
    vpmulld zmm27, zmm27, zmm20
    vpmulld zmm28, zmm28, zmm20
    vpmulld zmm29, zmm29, zmm20
    vcvtdq2ps zmm26, zmm26
    vcvtdq2ps zmm27, zmm27
    vcvtdq2ps zmm28, zmm28
    vcvtdq2ps zmm29, zmm29
    vsubps zmm27, zmm27, zmm26
    vmulps zmm27, zmm27, zmm9
    vaddps zmm27, zmm26, zmm27
    vsubps zmm29, zmm29, zmm28
    vmulps zmm9, zmm29, zmm9
    vaddps zmm9, zmm28, zmm9
    vsubps zmm9, zmm9, zmm27
    vmulps zmm10, zmm9, zmm10
    vaddps zmm10, zmm27, zmm10
    vsubps zmm10, zmm10, zmm24
    vmulps zmm11, zmm10, zmm11
    vaddps zmm11, zmm24, zmm11
    vbroadcastss zmm24, DWORD PTR [rip+.Lskyasm2_orbital_G72]
    vmulps zmm11, zmm11, zmm24
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G181]
    vmulps zmm3, zmm3, zmm10
    vmulps zmm4, zmm4, zmm10
    vmulps zmm10, zmm5, zmm10
    vmulps zmm5, zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G82]{1to16}
    vmulps zmm27, zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G149]{1to16}
    vmulps zmm9, zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G182]{1to16}
    vaddps zmm5, zmm3, zmm5
    vaddps zmm27, zmm4, zmm27
    vaddps zmm9, zmm10, zmm9
    vrndscaleps zmm10, zmm5, 1
    vrndscaleps zmm4, zmm27, 1
    vrndscaleps zmm3, zmm9, 1
    vaddps zmm28, zmm10, zmm12
    vaddps zmm29, zmm4, zmm12
    vaddps zmm12, zmm3, zmm12
    vsubps zmm10, zmm5, zmm10
    vmulps zmm5, zmm10, zmm10
    vmulps zmm10, zmm16, zmm10
    vsubps zmm10, zmm17, zmm10
    vmulps zmm10, zmm5, zmm10
    vsubps zmm4, zmm27, zmm4
    vmulps zmm27, zmm4, zmm4
    vmulps zmm4, zmm16, zmm4
    vsubps zmm4, zmm17, zmm4
    vmulps zmm4, zmm27, zmm4
    vsubps zmm3, zmm9, zmm3
    vmulps zmm9, zmm3, zmm3
    vmulps zmm3, zmm16, zmm3
    vsubps zmm3, zmm17, zmm3
    vmulps zmm3, zmm9, zmm3
    vpmulld zmm28, zmm28, zmm8
    vpmulld zmm29, zmm29, zmm7
    vpmulld zmm12, zmm12, zmm6
    vpaddd zmm18, zmm28, zmm18
    vpaddd zmm12, zmm29, zmm12
    vpaddd zmm12, zmm18, zmm12
    vpaddd zmm8, zmm12, zmm8
    vpaddd zmm7, zmm12, zmm7
    vpaddd zmm19, zmm12, zmm19
    vpsrld zmm18, zmm12, 15
    vpsrld zmm29, zmm8, 15
    vpsrld zmm28, zmm7, 15
    vpsrld zmm9, zmm19, 15
    vpxord zmm18, zmm12, zmm18
    vpxord zmm29, zmm8, zmm29
    vpxord zmm28, zmm7, zmm28
    vpxord zmm9, zmm19, zmm9
    vpmulld zmm18, zmm18, zmm20
    vpmulld zmm29, zmm29, zmm20
    vpmulld zmm28, zmm28, zmm20
    vpmulld zmm9, zmm9, zmm20
    vcvtdq2ps zmm18, zmm18
    vcvtdq2ps zmm29, zmm29
    vcvtdq2ps zmm28, zmm28
    vcvtdq2ps zmm9, zmm9
    vsubps zmm29, zmm29, zmm18
    vmulps zmm29, zmm29, zmm10
    vaddps zmm29, zmm18, zmm29
    vsubps zmm9, zmm9, zmm28
    vmulps zmm9, zmm9, zmm10
    vaddps zmm9, zmm28, zmm9
    vsubps zmm9, zmm9, zmm29
    vmulps zmm9, zmm9, zmm4
    vaddps zmm9, zmm29, zmm9
    vpaddd zmm6, zmm12, zmm6
    vpaddd zmm23, zmm12, zmm23
    vpaddd zmm14, zmm12, zmm14
    vpaddd zmm25, zmm12, zmm25
    vpsrld zmm12, zmm6, 15
    vpsrld zmm29, zmm23, 15
    vpsrld zmm28, zmm14, 15
    vpsrld zmm18, zmm25, 15
    vpxord zmm12, zmm6, zmm12
    vpxord zmm29, zmm23, zmm29
    vpxord zmm28, zmm14, zmm28
    vpxord zmm18, zmm25, zmm18
    vpmulld zmm12, zmm12, zmm20
    vpmulld zmm29, zmm29, zmm20
    vpmulld zmm28, zmm28, zmm20
    vpmulld zmm20, zmm18, zmm20
    vcvtdq2ps zmm12, zmm12
    vcvtdq2ps zmm29, zmm29
    vcvtdq2ps zmm28, zmm28
    vcvtdq2ps zmm20, zmm20
    vsubps zmm29, zmm29, zmm12
    vmulps zmm29, zmm29, zmm10
    vaddps zmm29, zmm12, zmm29
    vsubps zmm20, zmm20, zmm28
    vmulps zmm10, zmm20, zmm10
    vaddps zmm10, zmm28, zmm10
    vsubps zmm10, zmm10, zmm29
    vmulps zmm4, zmm10, zmm4
    vaddps zmm4, zmm29, zmm4
    vsubps zmm4, zmm4, zmm9
    vmulps zmm3, zmm4, zmm3
    vaddps zmm3, zmm9, zmm3
    vmulps zmm24, zmm3, zmm24
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G183]
    vmulps zmm3, zmm3, zmm11
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G184]
    vmulps zmm9, zmm9, zmm24
    vaddps zmm9, zmm3, zmm9
    vaddps zmm9, zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G87]{1to16}
    vmovups zmm3, [r8+2240]
    vsubps zmm3, zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G185]{1to16}
    vmulps zmm3, zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G186]{1to16}
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G18]
    vmaxps zmm3, zmm3, zmm4
    vminps zmm3, zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G22]{1to16}
    vmulps zmm29, zmm3, zmm3
    vmulps zmm3, zmm16, zmm3
    vsubps zmm3, zmm17, zmm3
    vmulps zmm3, zmm29, zmm3
    vmovaps [r8+2304], zmm0
    vmovaps [r8+2368], zmm2
    vmovaps [r8+2432], zmm1
    vmovaps [r8+2496], zmm11
    vmovaps [r8+2560], zmm24
    vmovaps [r8+2624], zmm9
    vmovaps [r8+2688], zmm3
    vcmpps k3, zmm4, zmm3, 17
    kortestw k3, k3
    jz .Lskyasm2_orbital_giant_no_detail
    /* Subpixel detail uses the original packet-wide width tests. */
    vmovups zmm0, [r8+2304]
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G187]
    vmulps zmm0, zmm0, zmm1
    vmovups zmm2, [r8+2368]
    vmulps zmm2, zmm2, zmm1
    vmovups zmm3, [r8+2432]
    vmulps zmm1, zmm3, zmm1
    vmovups zmm3, [r8+2560]
    vmulps zmm4, zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G123]{1to16}
    vaddps zmm0, zmm0, [r8+2496]
    vaddps zmm3, zmm2, zmm3
    vaddps zmm4, zmm1, zmm4
    vrndscaleps zmm1, zmm0, 1
    vrndscaleps zmm2, zmm3, 1
    vrndscaleps zmm5, zmm4, 1
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G62]
    vaddps zmm7, zmm1, zmm6
    vaddps zmm8, zmm2, zmm6
    vaddps zmm6, zmm5, zmm6
    vsubps zmm1, zmm0, zmm1
    vmulps zmm9, zmm1, zmm1
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G23]
    vmulps zmm1, zmm10, zmm1
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G24]
    vsubps zmm1, zmm11, zmm1
    vmulps zmm1, zmm9, zmm1
    vsubps zmm2, zmm3, zmm2
    vmulps zmm9, zmm2, zmm2
    vmulps zmm2, zmm10, zmm2
    vsubps zmm2, zmm11, zmm2
    vmulps zmm2, zmm9, zmm2
    vsubps zmm5, zmm4, zmm5
    vmulps zmm9, zmm5, zmm5
    vmulps zmm5, zmm10, zmm5
    vsubps zmm5, zmm11, zmm5
    vmulps zmm5, zmm9, zmm5
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G63]
    vpmulld zmm7, zmm7, zmm9
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_orbital_G64]
    vpmulld zmm8, zmm8, zmm12
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_orbital_G65]
    vpmulld zmm6, zmm6, zmm13
    vpaddd zmm7, zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G66]{1to16}
    vpaddd zmm6, zmm8, zmm6
    vpaddd zmm6, zmm7, zmm6
    vpaddd zmm9, zmm6, zmm9
    vpaddd zmm12, zmm6, zmm12
    vpaddd zmm7, zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G67]{1to16}
    vpsrld zmm8, zmm6, 15
    vpsrld zmm14, zmm9, 15
    vpsrld zmm15, zmm12, 15
    vpsrld zmm16, zmm7, 15
    vpxord zmm8, zmm6, zmm8
    vpxord zmm14, zmm9, zmm14
    vpxord zmm15, zmm12, zmm15
    vpxord zmm16, zmm7, zmm16
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G68]
    vpmulld zmm8, zmm8, zmm7
    vpmulld zmm14, zmm14, zmm7
    vpmulld zmm15, zmm15, zmm7
    vpmulld zmm16, zmm16, zmm7
    vcvtdq2ps zmm8, zmm8
    vcvtdq2ps zmm14, zmm14
    vcvtdq2ps zmm15, zmm15
    vcvtdq2ps zmm16, zmm16
    vsubps zmm14, zmm14, zmm8
    vmulps zmm14, zmm14, zmm1
    vaddps zmm14, zmm8, zmm14
    vsubps zmm16, zmm16, zmm15
    vmulps zmm16, zmm16, zmm1
    vaddps zmm16, zmm15, zmm16
    vsubps zmm16, zmm16, zmm14
    vmulps zmm16, zmm16, zmm2
    vaddps zmm16, zmm14, zmm16
    vpaddd zmm13, zmm6, zmm13
    vpaddd zmm14, zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G69]{1to16}
    vpaddd zmm15, zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G70]{1to16}
    vpaddd zmm6, zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G71]{1to16}
    vpsrld zmm8, zmm13, 15
    vpsrld zmm12, zmm14, 15
    vpsrld zmm9, zmm15, 15
    vpsrld zmm17, zmm6, 15
    vpxord zmm8, zmm13, zmm8
    vpxord zmm12, zmm14, zmm12
    vpxord zmm9, zmm15, zmm9
    vpxord zmm17, zmm6, zmm17
    vpmulld zmm8, zmm8, zmm7
    vpmulld zmm12, zmm12, zmm7
    vpmulld zmm9, zmm9, zmm7
    vpmulld zmm7, zmm17, zmm7
    vcvtdq2ps zmm8, zmm8
    vcvtdq2ps zmm12, zmm12
    vcvtdq2ps zmm9, zmm9
    vcvtdq2ps zmm7, zmm7
    vsubps zmm12, zmm12, zmm8
    vmulps zmm12, zmm12, zmm1
    vaddps zmm12, zmm8, zmm12
    vsubps zmm7, zmm7, zmm9
    vmulps zmm1, zmm7, zmm1
    vaddps zmm1, zmm9, zmm1
    vsubps zmm1, zmm1, zmm12
    vmulps zmm2, zmm1, zmm2
    vaddps zmm2, zmm12, zmm2
    vsubps zmm2, zmm2, zmm16
    vmulps zmm5, zmm2, zmm5
    vaddps zmm5, zmm16, zmm5
    vmulps zmm5, zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G72]{1to16}
    vmovups zmm16, [r8+2240]
    vsubps zmm16, zmm16, DWORD PTR [rip+.Lskyasm2_orbital_G188]{1to16}
    vmulps zmm16, zmm16, DWORD PTR [rip+.Lskyasm2_orbital_G189]{1to16}
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G18]
    vmaxps zmm16, zmm16, zmm2
    vminps zmm16, zmm16, DWORD PTR [rip+.Lskyasm2_orbital_G22]{1to16}
    vmulps zmm12, zmm16, zmm16
    vmulps zmm16, zmm10, zmm16
    vsubps zmm16, zmm11, zmm16
    vmulps zmm16, zmm12, zmm16
    vmovaps [r8+2752], zmm0
    vmovaps [r8+2816], zmm3
    vmovaps [r8+2880], zmm4
    vmovaps [r8+2944], zmm5
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G190]
    vmulps zmm5, zmm4, zmm5
    vmovaps [r8+3008], zmm5
    vmovaps [r8+3072], zmm16
    vcmpps k3, zmm2, zmm16, 17
    kortestw k3, k3
    jz .Lskyasm2_orbital_giant_no_micro
    vmovups zmm0, [r8+2880]
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G191]
    vmulps zmm2, zmm0, zmm1
    vmovups zmm3, [r8+2752]
    vmulps zmm4, zmm3, zmm1
    vmovups zmm5, [r8+2816]
    vmulps zmm1, zmm5, zmm1
    vaddps zmm2, zmm2, [r8+2560]
    vaddps zmm4, zmm4, [r8+2496]
    vaddps zmm1, zmm1, [r8+2944]
    vrndscaleps zmm6, zmm2, 1
    vrndscaleps zmm7, zmm4, 1
    vrndscaleps zmm8, zmm1, 1
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G62]
    vaddps zmm10, zmm6, zmm9
    vaddps zmm11, zmm7, zmm9
    vaddps zmm12, zmm8, zmm9
    vsubps zmm6, zmm2, zmm6
    vmulps zmm2, zmm6, zmm6
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_orbital_G23]
    vmulps zmm6, zmm13, zmm6
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_orbital_G24]
    vsubps zmm6, zmm14, zmm6
    vmulps zmm6, zmm2, zmm6
    vsubps zmm7, zmm4, zmm7
    vmulps zmm4, zmm7, zmm7
    vmulps zmm7, zmm13, zmm7
    vsubps zmm7, zmm14, zmm7
    vmulps zmm7, zmm4, zmm7
    vsubps zmm8, zmm1, zmm8
    vmulps zmm1, zmm8, zmm8
    vmulps zmm8, zmm13, zmm8
    vsubps zmm8, zmm14, zmm8
    vmulps zmm8, zmm1, zmm8
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G63]
    vpmulld zmm10, zmm10, zmm1
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G64]
    vpmulld zmm11, zmm11, zmm4
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G65]
    vpmulld zmm12, zmm12, zmm2
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_orbital_G66]
    vpaddd zmm10, zmm10, zmm15
    vpaddd zmm12, zmm11, zmm12
    vpaddd zmm12, zmm10, zmm12
    vpaddd zmm10, zmm12, zmm1
    vpaddd zmm11, zmm12, zmm4
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_orbital_G67]
    vpaddd zmm17, zmm12, zmm16
    vpsrld zmm18, zmm12, 15
    vpsrld zmm19, zmm10, 15
    vpsrld zmm20, zmm11, 15
    vpsrld zmm21, zmm17, 15
    vpxord zmm18, zmm12, zmm18
    vpxord zmm19, zmm10, zmm19
    vpxord zmm20, zmm11, zmm20
    vpxord zmm21, zmm17, zmm21
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G68]
    vpmulld zmm18, zmm18, zmm17
    vpmulld zmm19, zmm19, zmm17
    vpmulld zmm20, zmm20, zmm17
    vpmulld zmm21, zmm21, zmm17
    vcvtdq2ps zmm18, zmm18
    vcvtdq2ps zmm19, zmm19
    vcvtdq2ps zmm20, zmm20
    vcvtdq2ps zmm21, zmm21
    vsubps zmm19, zmm19, zmm18
    vmulps zmm19, zmm19, zmm6
    vaddps zmm19, zmm18, zmm19
    vsubps zmm21, zmm21, zmm20
    vmulps zmm21, zmm21, zmm6
    vaddps zmm21, zmm20, zmm21
    vsubps zmm21, zmm21, zmm19
    vmulps zmm21, zmm21, zmm7
    vaddps zmm21, zmm19, zmm21
    vpaddd zmm19, zmm12, zmm2
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_orbital_G69]
    vpaddd zmm18, zmm12, zmm20
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G70]
    vpaddd zmm10, zmm12, zmm11
    vbroadcastss zmm22, DWORD PTR [rip+.Lskyasm2_orbital_G71]
    vpaddd zmm12, zmm12, zmm22
    vpsrld zmm23, zmm19, 15
    vpsrld zmm24, zmm18, 15
    vpsrld zmm25, zmm10, 15
    vpsrld zmm26, zmm12, 15
    vpxord zmm23, zmm19, zmm23
    vpxord zmm24, zmm18, zmm24
    vpxord zmm25, zmm10, zmm25
    vpxord zmm26, zmm12, zmm26
    vpmulld zmm23, zmm23, zmm17
    vpmulld zmm24, zmm24, zmm17
    vpmulld zmm25, zmm25, zmm17
    vpmulld zmm26, zmm26, zmm17
    vcvtdq2ps zmm23, zmm23
    vcvtdq2ps zmm24, zmm24
    vcvtdq2ps zmm25, zmm25
    vcvtdq2ps zmm26, zmm26
    vsubps zmm24, zmm24, zmm23
    vmulps zmm24, zmm24, zmm6
    vaddps zmm24, zmm23, zmm24
    vsubps zmm26, zmm26, zmm25
    vmulps zmm6, zmm26, zmm6
    vaddps zmm6, zmm25, zmm6
    vsubps zmm6, zmm6, zmm24
    vmulps zmm7, zmm6, zmm7
    vaddps zmm7, zmm24, zmm7
    vsubps zmm7, zmm7, zmm21
    vmulps zmm8, zmm7, zmm8
    vaddps zmm8, zmm21, zmm8
    vbroadcastss zmm21, DWORD PTR [rip+.Lskyasm2_orbital_G72]
    vmulps zmm8, zmm8, zmm21
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G192]
    vmulps zmm3, zmm3, zmm7
    vmulps zmm5, zmm5, zmm7
    vmulps zmm7, zmm0, zmm7
    vrndscaleps zmm0, zmm3, 1
    vrndscaleps zmm24, zmm5, 1
    vrndscaleps zmm6, zmm7, 1
    vaddps zmm25, zmm0, zmm9
    vaddps zmm26, zmm24, zmm9
    vaddps zmm9, zmm6, zmm9
    vsubps zmm0, zmm3, zmm0
    vmulps zmm3, zmm0, zmm0
    vmulps zmm0, zmm13, zmm0
    vsubps zmm0, zmm14, zmm0
    vmulps zmm0, zmm3, zmm0
    vsubps zmm24, zmm5, zmm24
    vmulps zmm5, zmm24, zmm24
    vmulps zmm24, zmm13, zmm24
    vsubps zmm24, zmm14, zmm24
    vmulps zmm24, zmm5, zmm24
    vsubps zmm6, zmm7, zmm6
    vmulps zmm7, zmm6, zmm6
    vmulps zmm6, zmm13, zmm6
    vsubps zmm6, zmm14, zmm6
    vmulps zmm6, zmm7, zmm6
    vpmulld zmm25, zmm25, zmm1
    vpmulld zmm26, zmm26, zmm4
    vpmulld zmm9, zmm9, zmm2
    vpaddd zmm15, zmm25, zmm15
    vpaddd zmm9, zmm26, zmm9
    vpaddd zmm9, zmm15, zmm9
    vpaddd zmm1, zmm9, zmm1
    vpaddd zmm4, zmm9, zmm4
    vpaddd zmm16, zmm9, zmm16
    vpsrld zmm15, zmm9, 15
    vpsrld zmm26, zmm1, 15
    vpsrld zmm25, zmm4, 15
    vpsrld zmm7, zmm16, 15
    vpxord zmm15, zmm9, zmm15
    vpxord zmm26, zmm1, zmm26
    vpxord zmm25, zmm4, zmm25
    vpxord zmm7, zmm16, zmm7
    vpmulld zmm15, zmm15, zmm17
    vpmulld zmm26, zmm26, zmm17
    vpmulld zmm25, zmm25, zmm17
    vpmulld zmm7, zmm7, zmm17
    vcvtdq2ps zmm15, zmm15
    vcvtdq2ps zmm26, zmm26
    vcvtdq2ps zmm25, zmm25
    vcvtdq2ps zmm7, zmm7
    vsubps zmm26, zmm26, zmm15
    vmulps zmm26, zmm26, zmm0
    vaddps zmm26, zmm15, zmm26
    vsubps zmm7, zmm7, zmm25
    vmulps zmm7, zmm7, zmm0
    vaddps zmm7, zmm25, zmm7
    vsubps zmm7, zmm7, zmm26
    vmulps zmm7, zmm7, zmm24
    vaddps zmm7, zmm26, zmm7
    vpaddd zmm2, zmm9, zmm2
    vpaddd zmm20, zmm9, zmm20
    vpaddd zmm11, zmm9, zmm11
    vpaddd zmm22, zmm9, zmm22
    vpsrld zmm9, zmm2, 15
    vpsrld zmm26, zmm20, 15
    vpsrld zmm25, zmm11, 15
    vpsrld zmm15, zmm22, 15
    vpxord zmm9, zmm2, zmm9
    vpxord zmm26, zmm20, zmm26
    vpxord zmm25, zmm11, zmm25
    vpxord zmm15, zmm22, zmm15
    vpmulld zmm9, zmm9, zmm17
    vpmulld zmm26, zmm26, zmm17
    vpmulld zmm25, zmm25, zmm17
    vpmulld zmm17, zmm15, zmm17
    vcvtdq2ps zmm9, zmm9
    vcvtdq2ps zmm26, zmm26
    vcvtdq2ps zmm25, zmm25
    vcvtdq2ps zmm17, zmm17
    vsubps zmm26, zmm26, zmm9
    vmulps zmm26, zmm26, zmm0
    vaddps zmm26, zmm9, zmm26
    vsubps zmm17, zmm17, zmm25
    vmulps zmm0, zmm17, zmm0
    vaddps zmm0, zmm25, zmm0
    vsubps zmm0, zmm0, zmm26
    vmulps zmm24, zmm0, zmm24
    vaddps zmm24, zmm26, zmm24
    vsubps zmm24, zmm24, zmm7
    vmulps zmm6, zmm24, zmm6
    vaddps zmm6, zmm7, zmm6
    vmulps zmm21, zmm6, zmm21
    vmulps zmm8, zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G193]{1to16}
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G194]
    vmulps zmm21, zmm6, zmm21
    vaddps zmm21, zmm8, zmm21
    vmovups zmm8, [r8+3072]
    vmulps zmm21, zmm8, zmm21
    vmovups zmm8, [r8+3008]
    vaddps zmm21, zmm8, zmm21
    vmovaps [r8+3008], zmm21
.Lskyasm2_orbital_giant_no_micro:
    vmovups zmm0, [r8+2560]
    vandps zmm0, zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G3]{1to16}
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G195]
    vmulps zmm0, zmm1, zmm0
    vmovups zmm1, [r8+3008]
    vsubps zmm0, zmm1, zmm0
    vmovups zmm1, [r8+2688]
    vmulps zmm0, zmm1, zmm0
    vmovups zmm1, [r8+2624]
    vaddps zmm0, zmm1, zmm0
    vmovaps [r8+2624], zmm0
.Lskyasm2_orbital_giant_no_detail:
    vmovups zmm0, [r8+2112]
    vsubps zmm1, zmm0, [r8+896]
    vsubps zmm1, zmm1, [r8+2624]
    vsubps zmm2, zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G196]{1to16}
    vmulps zmm2, zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G197]{1to16}
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G18]
    vmaxps zmm2, zmm2, zmm3
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G22]
    vminps zmm2, zmm2, zmm4
    vmulps zmm5, zmm2, zmm2
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G23]
    vmulps zmm2, zmm6, zmm2
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G24]
    vsubps zmm2, zmm7, zmm2
    vmulps zmm2, zmm5, zmm2
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G198]
    vmovups zmm8, [r8+2496]
    vmulps zmm5, zmm5, zmm8
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G199]
    vaddps zmm5, zmm9, zmm5
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G200]
    vmovups zmm10, [r8+2560]
    vmulps zmm9, zmm9, zmm10
    vaddps zmm9, zmm5, zmm9
    vmulps zmm9, zmm2, zmm9
    vsubps zmm2, zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G201]{1to16}
    vmulps zmm2, zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G202]{1to16}
    vmaxps zmm2, zmm2, zmm3
    vminps zmm2, zmm2, zmm4
    vmulps zmm5, zmm2, zmm2
    vmulps zmm2, zmm6, zmm2
    vsubps zmm2, zmm7, zmm2
    vmulps zmm2, zmm5, zmm2
    vaddps zmm2, zmm9, zmm2
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G203]
    vmulps zmm8, zmm9, zmm8
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G204]
    vaddps zmm8, zmm9, zmm8
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G73]
    vmulps zmm10, zmm9, zmm10
    vaddps zmm10, zmm8, zmm10
    vmaxps zmm10, zmm10, zmm3
    vminps zmm10, zmm10, zmm4
    vmovaps [r8+3136], zmm1
    vmovaps [r8+3200], zmm2
    vmovaps [r8+3264], zmm10
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G205]
    vcmpps k3, zmm10, zmm2, 17
    kandw k3, k3, k2
    /* Distance-based step and molecular haze to the next position. */
    vmovups zmm2, [r8+2240]
    vmulps zmm2, zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G206]{1to16}
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G207]
    vminps zmm2, zmm10, zmm2
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G208]
    vaddps zmm2, zmm10, zmm2
    vmulps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G209]{1to16}
    vmaxps zmm1, zmm2, zmm1
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G210]
    vminps zmm1, zmm2, zmm1
    vmovups zmm2, [r8+1472]
    vsubps zmm2, zmm2, [r8+1408]
    vmaxps zmm2, zmm3, zmm2
    vminps zmm2, zmm1, zmm2
    vmovaps zmm2{k2}{z}, zmm2
    vmovaps [r8+3328], zmm2
    vsubps zmm1, zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G211]{1to16}
    vmulps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G212]{1to16}
    vmaxps zmm1, zmm1, zmm3
    vminps zmm1, zmm1, zmm4
    vmulps zmm10, zmm1, zmm1
    vmulps zmm1, zmm6, zmm1
    vsubps zmm1, zmm7, zmm1
    vmulps zmm1, zmm10, zmm1
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G213]
    vmulps zmm1, zmm10, zmm1
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G46]
    vaddps zmm1, zmm10, zmm1
    vsubps zmm10, zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G214]{1to16}
    vmulps zmm10, zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G215]{1to16}
    vmaxps zmm10, zmm10, zmm3
    vminps zmm10, zmm10, zmm4
    vmulps zmm8, zmm10, zmm10
    vmulps zmm10, zmm6, zmm10
    vsubps zmm10, zmm7, zmm10
    vmulps zmm10, zmm8, zmm10
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G216]
    vmulps zmm10, zmm8, zmm10
    vaddps zmm10, zmm1, zmm10
    vsubps zmm1, zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G217]{1to16}
    vmulps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G218]{1to16}
    vmaxps zmm1, zmm1, zmm3
    vminps zmm1, zmm1, zmm4
    vmulps zmm8, zmm1, zmm1
    vmulps zmm1, zmm6, zmm1
    vsubps zmm1, zmm7, zmm1
    vmulps zmm1, zmm8, zmm1
    vmulps zmm1, zmm10, zmm1
    vmulps zmm1, zmm2, zmm1
    vmaxps zmm1, zmm1, zmm3
    vmulps zmm2, zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G219]{1to16}
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G76]
    vaddps zmm2, zmm10, zmm2
    vmulps zmm2, zmm1, zmm2
    vaddps zmm2, zmm4, zmm2
    vmulps zmm2, zmm1, zmm2
    vaddps zmm2, zmm4, zmm2
    vdivps zmm2, zmm4, zmm2
    vsubps zmm0, zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G220]{1to16}
    vmulps zmm0, zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G221]{1to16}
    vmaxps zmm0, zmm0, zmm3
    vminps zmm0, zmm0, zmm4
    vmulps zmm1, zmm0, zmm0
    vmulps zmm0, zmm6, zmm0
    vsubps zmm0, zmm7, zmm0
    vmulps zmm0, zmm1, zmm0
    vmovups zmm1, [r8+2176]
    vsubps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G222]{1to16}
    vmulps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G223]{1to16}
    vmaxps zmm3, zmm1, zmm3
    vminps zmm3, zmm3, zmm4
    vmulps zmm1, zmm3, zmm3
    vmulps zmm3, zmm6, zmm3
    vsubps zmm3, zmm7, zmm3
    vmulps zmm3, zmm1, zmm3
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G224]
    vmulps zmm1, zmm1, [rdi+512]
    vsubps zmm1, zmm4, zmm1
    vmulps zmm1, zmm3, zmm1
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G229]
    vmulps zmm3, zmm3, zmm1
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G230]
    vmulps zmm7, zmm7, zmm1
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G231]
    vmulps zmm6, zmm6, zmm1
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G225]
    vaddps zmm3, zmm10, zmm3
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G226]
    vaddps zmm7, zmm10, zmm7
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G227]
    vaddps zmm6, zmm10, zmm6
    vmulps zmm1, zmm1, [r8+1344]
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G232]
    vmulps zmm10, zmm10, zmm1
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G233]
    vmulps zmm8, zmm8, zmm1
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G234]
    vmulps zmm1, zmm9, zmm1
    vaddps zmm10, zmm3, zmm10
    vaddps zmm8, zmm7, zmm8
    vaddps zmm1, zmm6, zmm1
    vmulps zmm0, zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G236]{1to16}
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G100]
    vsubps zmm6, zmm6, zmm10
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G235]
    vsubps zmm7, zmm7, zmm8
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G126]
    vsubps zmm3, zmm3, zmm1
    vmulps zmm6, zmm6, zmm0
    vmulps zmm7, zmm7, zmm0
    vmulps zmm0, zmm3, zmm0
    vaddps zmm6, zmm10, zmm6
    vaddps zmm7, zmm8, zmm7
    vaddps zmm0, zmm1, zmm0
    vsubps zmm4, zmm4, zmm2
    vmovups zmm1, [r8+1792]
    vmulps zmm4, zmm1, zmm4
    vmulps zmm6, zmm6, zmm4
    vmulps zmm7, zmm7, zmm4
    vmulps zmm0, zmm0, zmm4
    vmovups zmm8, [r8+1600]
    vaddps zmm6, zmm8, zmm6
    vmovups zmm8, [r8+1664]
    vaddps zmm7, zmm8, zmm7
    vmovups zmm8, [r8+1728]
    vaddps zmm0, zmm8, zmm0
    vmovaps [r8+1600], zmm6
    vmovaps [r8+1664], zmm7
    vmovaps [r8+1728], zmm0
    vmovups zmm0, [r8+1856]
    vaddps zmm4, zmm0, zmm4
    vmovaps [r8+1856], zmm4
    vmulps zmm2, zmm1, zmm2
    vmovaps [r8+1792], zmm2
    kortestw k3, k3
    jz .Lskyasm2_orbital_giant_next
    /* Aurelia::lightAt. Three optical paths through the same condensate. */
    vbroadcastss zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G237]
    vmovups zmm1, [r8+2176]
    vcmpps k4, zmm0, zmm1, 17
    kandw k4, k3, k4
    kortestw k4, k4
    jnz .Lskyasm2_orbital_orbit_day
    vmovups zmm0, [r8+2112]
    vsubps zmm0, zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G143]{1to16}
    vmulps zmm0, zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G238]{1to16}
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G18]
    vmaxps zmm0, zmm0, zmm2
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G22]
    vminps zmm0, zmm0, zmm3
    vmulps zmm4, zmm0, zmm0
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G23]
    vmulps zmm0, zmm5, zmm0
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G24]
    vsubps zmm0, zmm6, zmm0
    vmulps zmm0, zmm4, zmm0
    vsubps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G239]{1to16}
    vmulps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G240]{1to16}
    vmaxps zmm1, zmm1, zmm2
    vminps zmm1, zmm1, zmm3
    vmulps zmm4, zmm1, zmm1
    vmulps zmm1, zmm5, zmm1
    vsubps zmm1, zmm6, zmm1
    vmulps zmm1, zmm4, zmm1
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G241]
    vmovups zmm6, [r8+704]
    vsubps zmm4, zmm4, zmm6
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G242]
    vmovups zmm7, [r8+768]
    vsubps zmm5, zmm5, zmm7
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G243]
    vmovups zmm9, [r8+832]
    vsubps zmm8, zmm8, zmm9
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G244]
    vmulps zmm4, zmm4, zmm10
    vmulps zmm5, zmm5, zmm10
    vmulps zmm10, zmm8, zmm10
    vaddps zmm4, zmm6, zmm4
    vaddps zmm5, zmm7, zmm5
    vaddps zmm10, zmm9, zmm10
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G245]
    vmovups zmm7, [r8+3264]
    vmulps zmm9, zmm9, zmm7
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G246]
    vaddps zmm9, zmm6, zmm9
    vmulps zmm4, zmm4, zmm9
    vmulps zmm5, zmm5, zmm9
    vmulps zmm9, zmm10, zmm9
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G253]
    vmulps zmm10, zmm10, [r8+1152]
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G254]
    vmulps zmm6, zmm6, [r8+1024]
    vaddps zmm6, zmm10, zmm6
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G255]
    vmulps zmm10, zmm10, zmm6
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G256]
    vmulps zmm8, zmm8, zmm6
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G257]
    vmulps zmm6, zmm11, zmm6
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G247]
    vaddps zmm10, zmm11, zmm10
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G248]
    vaddps zmm8, zmm11, zmm8
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G249]
    vaddps zmm6, zmm11, zmm6
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G258]
    vmulps zmm7, zmm11, zmm7
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G9]
    vaddps zmm7, zmm11, zmm7
    vmulps zmm10, zmm10, zmm7
    vmulps zmm8, zmm8, zmm7
    vmulps zmm7, zmm6, zmm7
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G259]
    vmulps zmm1, zmm6, zmm1
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G108]
    vaddps zmm1, zmm6, zmm1
    vmulps zmm4, zmm4, zmm1
    vmulps zmm5, zmm5, zmm1
    vmulps zmm1, zmm9, zmm1
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G260]
    vmulps zmm9, zmm9, zmm0
    vsubps zmm9, zmm3, zmm9
    vmulps zmm4, zmm4, zmm9
    vmulps zmm5, zmm5, zmm9
    vmulps zmm9, zmm1, zmm9
    vmulps zmm10, zmm10, zmm0
    vmulps zmm8, zmm8, zmm0
    vmulps zmm0, zmm7, zmm0
    vaddps zmm10, zmm4, zmm10
    vaddps zmm8, zmm5, zmm8
    vaddps zmm0, zmm9, zmm0
    vmovups zmm9, [r8+3328]
    vmulps zmm9, zmm9, [r8+3200]
    vmulps zmm9, zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G261]{1to16}
    vmaxps zmm2, zmm9, zmm2
    vmulps zmm9, zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G219]{1to16}
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G76]
    vaddps zmm9, zmm5, zmm9
    vmulps zmm9, zmm2, zmm9
    vaddps zmm9, zmm3, zmm9
    vmulps zmm9, zmm2, zmm9
    vaddps zmm9, zmm3, zmm9
    vdivps zmm9, zmm3, zmm9
    vblendmps zmm9{k3}, zmm3, zmm9
    vsubps zmm3, zmm3, zmm9
    vmovups zmm2, [r8+1792]
    vmulps zmm3, zmm2, zmm3
    vmulps zmm10, zmm10, zmm3
    vmulps zmm8, zmm8, zmm3
    vmulps zmm0, zmm0, zmm3
    vmovups zmm5, [r8+1600]
    vaddps zmm10, zmm5, zmm10
    vmovups zmm5, [r8+1664]
    vaddps zmm8, zmm5, zmm8
    vmovups zmm5, [r8+1728]
    vaddps zmm0, zmm5, zmm0
    vmovaps [r8+1600], zmm10
    vmovaps [r8+1664], zmm8
    vmovaps [r8+1728], zmm0
    vmovups zmm0, [r8+1856]
    vaddps zmm3, zmm0, zmm3
    vmovaps [r8+1856], zmm3
    vmulps zmm9, zmm2, zmm9
    vmovaps [r8+1792], zmm9
    jmp .Lskyasm2_orbital_giant_next
.Lskyasm2_orbital_orbit_day:
    vbroadcastss zmm0, DWORD PTR [rcx+24]
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G188]
    vmulps zmm2, zmm0, zmm1
    vbroadcastss zmm3, DWORD PTR [rcx+28]
    vmulps zmm4, zmm3, zmm1
    vbroadcastss zmm5, DWORD PTR [rcx+32]
    vmulps zmm1, zmm5, zmm1
    vmovups zmm6, [r8+1920]
    vaddps zmm2, zmm6, zmm2
    vmovups zmm7, [r8+1984]
    vaddps zmm4, zmm7, zmm4
    vmovups zmm8, [r8+2048]
    vaddps zmm1, zmm8, zmm1
    vmulps zmm9, zmm2, zmm2
    vmulps zmm10, zmm4, zmm4
    vaddps zmm10, zmm9, zmm10
    vmulps zmm9, zmm1, zmm1
    vaddps zmm9, zmm10, zmm9
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G18]
    vmaxps zmm9, zmm9, zmm10
    vsqrtps zmm9, zmm9
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G4]
    vsubps zmm9, zmm9, zmm11
    vbroadcastss zmm12, DWORD PTR [rcx+60]
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_orbital_G175]
    vmulps zmm14, zmm12, zmm13
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_orbital_G176]
    vmulps zmm16, zmm9, zmm15
    vaddps zmm16, zmm14, zmm16
    vmovups zmm14, [r8+320]
    vmulps zmm17, zmm14, zmm16
    vmovups zmm18, [r8+384]
    vmulps zmm19, zmm18, zmm16
    vmovups zmm20, [r8+448]
    vmulps zmm16, zmm20, zmm16
    vaddps zmm17, zmm2, zmm17
    vaddps zmm19, zmm4, zmm19
    vaddps zmm16, zmm1, zmm16
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G177]
    vmulps zmm17, zmm17, zmm1
    vmulps zmm19, zmm19, zmm1
    vmulps zmm16, zmm16, zmm1
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G178]
    vaddps zmm2, zmm17, zmm4
    vbroadcastss zmm21, DWORD PTR [rip+.Lskyasm2_orbital_G179]
    vaddps zmm22, zmm19, zmm21
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_orbital_G180]
    vaddps zmm24, zmm16, zmm23
    vrndscaleps zmm25, zmm2, 1
    vrndscaleps zmm26, zmm22, 1
    vrndscaleps zmm27, zmm24, 1
    vbroadcastss zmm28, DWORD PTR [rip+.Lskyasm2_orbital_G62]
    vaddps zmm29, zmm25, zmm28
    vaddps zmm30, zmm26, zmm28
    vaddps zmm31, zmm27, zmm28
    vsubps zmm25, zmm2, zmm25
    vmulps zmm2, zmm25, zmm25
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_orbital_G23]
    vmulps zmm25, zmm23, zmm25
    vbroadcastss zmm21, DWORD PTR [rip+.Lskyasm2_orbital_G24]
    vsubps zmm25, zmm21, zmm25
    vmulps zmm25, zmm2, zmm25
    vsubps zmm26, zmm22, zmm26
    vmulps zmm22, zmm26, zmm26
    vmulps zmm26, zmm23, zmm26
    vsubps zmm26, zmm21, zmm26
    vmulps zmm26, zmm22, zmm26
    vsubps zmm27, zmm24, zmm27
    vmulps zmm24, zmm27, zmm27
    vmulps zmm27, zmm23, zmm27
    vsubps zmm27, zmm21, zmm27
    vmulps zmm27, zmm24, zmm27
    vbroadcastss zmm24, DWORD PTR [rip+.Lskyasm2_orbital_G63]
    vpmulld zmm29, zmm29, zmm24
    vbroadcastss zmm22, DWORD PTR [rip+.Lskyasm2_orbital_G64]
    vpmulld zmm30, zmm30, zmm22
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G65]
    vpmulld zmm31, zmm31, zmm2
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G66]
    vpaddd zmm29, zmm29, zmm4
    vpaddd zmm31, zmm30, zmm31
    vpaddd zmm31, zmm29, zmm31
    vpaddd zmm29, zmm31, zmm24
    vpaddd zmm30, zmm31, zmm22
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G67]
    vpaddd zmm20, zmm31, zmm1
    vpsrld zmm18, zmm31, 15
    vpsrld zmm14, zmm29, 15
    vpsrld zmm15, zmm30, 15
    vpsrld zmm12, zmm20, 15
    vpxord zmm18, zmm31, zmm18
    vpxord zmm14, zmm29, zmm14
    vpxord zmm15, zmm30, zmm15
    vpxord zmm12, zmm20, zmm12
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_orbital_G68]
    vpmulld zmm18, zmm18, zmm20
    vpmulld zmm14, zmm14, zmm20
    vpmulld zmm15, zmm15, zmm20
    vpmulld zmm12, zmm12, zmm20
    vcvtdq2ps zmm18, zmm18
    vcvtdq2ps zmm14, zmm14
    vcvtdq2ps zmm15, zmm15
    vcvtdq2ps zmm12, zmm12
    vsubps zmm14, zmm14, zmm18
    vmulps zmm14, zmm14, zmm25
    vaddps zmm14, zmm18, zmm14
    vsubps zmm12, zmm12, zmm15
    vmulps zmm12, zmm12, zmm25
    vaddps zmm12, zmm15, zmm12
    vsubps zmm12, zmm12, zmm14
    vmulps zmm12, zmm12, zmm26
    vaddps zmm12, zmm14, zmm12
    vpaddd zmm14, zmm31, zmm2
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_orbital_G69]
    vpaddd zmm18, zmm31, zmm15
    vbroadcastss zmm30, DWORD PTR [rip+.Lskyasm2_orbital_G70]
    vpaddd zmm29, zmm31, zmm30
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_orbital_G71]
    vpaddd zmm31, zmm31, zmm13
    vpsrld zmm11, zmm14, 15
    vpsrld zmm8, zmm18, 15
    vpsrld zmm7, zmm29, 15
    vpsrld zmm6, zmm31, 15
    vpxord zmm11, zmm14, zmm11
    vpxord zmm8, zmm18, zmm8
    vpxord zmm7, zmm29, zmm7
    vpxord zmm6, zmm31, zmm6
    vpmulld zmm11, zmm11, zmm20
    vpmulld zmm8, zmm8, zmm20
    vpmulld zmm7, zmm7, zmm20
    vpmulld zmm6, zmm6, zmm20
    vcvtdq2ps zmm11, zmm11
    vcvtdq2ps zmm8, zmm8
    vcvtdq2ps zmm7, zmm7
    vcvtdq2ps zmm6, zmm6
    vsubps zmm8, zmm8, zmm11
    vmulps zmm8, zmm8, zmm25
    vaddps zmm8, zmm11, zmm8
    vsubps zmm6, zmm6, zmm7
    vmulps zmm25, zmm6, zmm25
    vaddps zmm25, zmm7, zmm25
    vsubps zmm25, zmm25, zmm8
    vmulps zmm26, zmm25, zmm26
    vaddps zmm26, zmm8, zmm26
    vsubps zmm26, zmm26, zmm12
    vmulps zmm27, zmm26, zmm27
    vaddps zmm27, zmm12, zmm27
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_orbital_G72]
    vmulps zmm27, zmm27, zmm12
    vbroadcastss zmm26, DWORD PTR [rip+.Lskyasm2_orbital_G181]
    vmulps zmm16, zmm16, zmm26
    vmulps zmm17, zmm17, zmm26
    vmulps zmm19, zmm19, zmm26
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G82]
    vmulps zmm25, zmm27, zmm8
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G149]
    vmulps zmm6, zmm27, zmm7
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G182]
    vmulps zmm31, zmm27, zmm11
    vaddps zmm25, zmm16, zmm25
    vaddps zmm6, zmm17, zmm6
    vaddps zmm31, zmm19, zmm31
    vrndscaleps zmm19, zmm25, 1
    vrndscaleps zmm17, zmm6, 1
    vrndscaleps zmm16, zmm31, 1
    vaddps zmm29, zmm19, zmm28
    vaddps zmm18, zmm17, zmm28
    vaddps zmm14, zmm16, zmm28
    vsubps zmm19, zmm25, zmm19
    vmulps zmm25, zmm19, zmm19
    vmulps zmm19, zmm23, zmm19
    vsubps zmm19, zmm21, zmm19
    vmulps zmm19, zmm25, zmm19
    vsubps zmm17, zmm6, zmm17
    vmulps zmm6, zmm17, zmm17
    vmulps zmm17, zmm23, zmm17
    vsubps zmm17, zmm21, zmm17
    vmulps zmm17, zmm6, zmm17
    vsubps zmm16, zmm31, zmm16
    vmulps zmm31, zmm16, zmm16
    vmulps zmm16, zmm23, zmm16
    vsubps zmm16, zmm21, zmm16
    vmulps zmm16, zmm31, zmm16
    vpmulld zmm29, zmm29, zmm24
    vpmulld zmm18, zmm18, zmm22
    vpmulld zmm14, zmm14, zmm2
    vpaddd zmm29, zmm29, zmm4
    vpaddd zmm14, zmm18, zmm14
    vpaddd zmm14, zmm29, zmm14
    vpaddd zmm29, zmm14, zmm24
    vpaddd zmm18, zmm14, zmm22
    vpaddd zmm31, zmm14, zmm1
    vpsrld zmm6, zmm14, 15
    vpsrld zmm25, zmm29, 15
    vpsrld zmm11, zmm18, 15
    vpsrld zmm7, zmm31, 15
    vpxord zmm6, zmm14, zmm6
    vpxord zmm25, zmm29, zmm25
    vpxord zmm11, zmm18, zmm11
    vpxord zmm7, zmm31, zmm7
    vpmulld zmm6, zmm6, zmm20
    vpmulld zmm25, zmm25, zmm20
    vpmulld zmm11, zmm11, zmm20
    vpmulld zmm7, zmm7, zmm20
    vcvtdq2ps zmm6, zmm6
    vcvtdq2ps zmm25, zmm25
    vcvtdq2ps zmm11, zmm11
    vcvtdq2ps zmm7, zmm7
    vsubps zmm25, zmm25, zmm6
    vmulps zmm25, zmm25, zmm19
    vaddps zmm25, zmm6, zmm25
    vsubps zmm7, zmm7, zmm11
    vmulps zmm7, zmm7, zmm19
    vaddps zmm7, zmm11, zmm7
    vsubps zmm7, zmm7, zmm25
    vmulps zmm7, zmm7, zmm17
    vaddps zmm7, zmm25, zmm7
    vpaddd zmm25, zmm14, zmm2
    vpaddd zmm11, zmm14, zmm15
    vpaddd zmm6, zmm14, zmm30
    vpaddd zmm14, zmm14, zmm13
    vpsrld zmm31, zmm25, 15
    vpsrld zmm18, zmm11, 15
    vpsrld zmm29, zmm6, 15
    vpsrld zmm8, zmm14, 15
    vpxord zmm31, zmm25, zmm31
    vpxord zmm18, zmm11, zmm18
    vpxord zmm29, zmm6, zmm29
    vpxord zmm8, zmm14, zmm8
    vpmulld zmm31, zmm31, zmm20
    vpmulld zmm18, zmm18, zmm20
    vpmulld zmm29, zmm29, zmm20
    vpmulld zmm8, zmm8, zmm20
    vcvtdq2ps zmm31, zmm31
    vcvtdq2ps zmm18, zmm18
    vcvtdq2ps zmm29, zmm29
    vcvtdq2ps zmm8, zmm8
    vsubps zmm18, zmm18, zmm31
    vmulps zmm18, zmm18, zmm19
    vaddps zmm18, zmm31, zmm18
    vsubps zmm8, zmm8, zmm29
    vmulps zmm19, zmm8, zmm19
    vaddps zmm19, zmm29, zmm19
    vsubps zmm19, zmm19, zmm18
    vmulps zmm17, zmm19, zmm17
    vaddps zmm17, zmm18, zmm17
    vsubps zmm17, zmm17, zmm7
    vmulps zmm16, zmm17, zmm16
    vaddps zmm16, zmm7, zmm16
    vmulps zmm16, zmm16, zmm12
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G183]
    vmulps zmm17, zmm7, zmm27
    vbroadcastss zmm18, DWORD PTR [rip+.Lskyasm2_orbital_G184]
    vmulps zmm19, zmm18, zmm16
    vaddps zmm19, zmm17, zmm19
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G87]
    vaddps zmm19, zmm19, zmm17
    vmovups zmm29, [r8+896]
    vsubps zmm8, zmm9, zmm29
    vsubps zmm19, zmm8, zmm19
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G196]
    vsubps zmm19, zmm19, zmm8
    vbroadcastss zmm31, DWORD PTR [rip+.Lskyasm2_orbital_G197]
    vmulps zmm19, zmm19, zmm31
    vmaxps zmm19, zmm19, zmm10
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_orbital_G22]
    vminps zmm19, zmm19, zmm14
    vmulps zmm6, zmm19, zmm19
    vmulps zmm19, zmm23, zmm19
    vsubps zmm19, zmm21, zmm19
    vmulps zmm19, zmm6, zmm19
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G198]
    vmulps zmm27, zmm6, zmm27
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G199]
    vaddps zmm27, zmm11, zmm27
    vbroadcastss zmm25, DWORD PTR [rip+.Lskyasm2_orbital_G200]
    vmulps zmm16, zmm25, zmm16
    vaddps zmm16, zmm27, zmm16
    vmulps zmm16, zmm19, zmm16
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_orbital_G201]
    vsubps zmm9, zmm9, zmm19
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_orbital_G202]
    vmulps zmm9, zmm9, zmm27
    vmaxps zmm9, zmm9, zmm10
    vminps zmm9, zmm9, zmm14
    vmulps zmm27, zmm9, zmm9
    vmulps zmm9, zmm23, zmm9
    vsubps zmm9, zmm21, zmm9
    vmulps zmm9, zmm27, zmm9
    vaddps zmm9, zmm16, zmm9
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_orbital_G145]
    vmulps zmm27, zmm0, zmm16
    vmulps zmm3, zmm3, zmm16
    vmulps zmm16, zmm5, zmm16
    vmovups zmm5, [r8+1920]
    vaddps zmm27, zmm5, zmm27
    vmovups zmm5, [r8+1984]
    vaddps zmm3, zmm5, zmm3
    vmovups zmm5, [r8+2048]
    vaddps zmm16, zmm5, zmm16
    vmulps zmm5, zmm27, zmm27
    vmovaps [r8+.Lskyasm2_orbital_Gspill+0], zmm9
    vmulps zmm9, zmm3, zmm3
    vaddps zmm9, zmm5, zmm9
    vmulps zmm5, zmm16, zmm16
    vaddps zmm5, zmm9, zmm5
    vmaxps zmm5, zmm5, zmm10
    vsqrtps zmm5, zmm5
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G4]
    vsubps zmm5, zmm5, zmm9
    vbroadcastss zmm9, DWORD PTR [rcx+60]
    vbroadcastss zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G175]
    vmulps zmm9, zmm9, zmm0
    vbroadcastss zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G176]
    vmulps zmm0, zmm5, zmm0
    vaddps zmm0, zmm9, zmm0
    vmovups zmm9, [r8+320]
    vmulps zmm9, zmm9, zmm0
    vmovups zmm19, [r8+384]
    vmulps zmm19, zmm19, zmm0
    vmovups zmm25, [r8+448]
    vmulps zmm0, zmm25, zmm0
    vaddps zmm9, zmm27, zmm9
    vaddps zmm19, zmm3, zmm19
    vaddps zmm0, zmm16, zmm0
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_orbital_G177]
    vmulps zmm9, zmm9, zmm16
    vmulps zmm19, zmm19, zmm16
    vmulps zmm0, zmm0, zmm16
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G178]
    vaddps zmm27, zmm9, zmm3
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G179]
    vaddps zmm3, zmm19, zmm3
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_orbital_G180]
    vaddps zmm16, zmm0, zmm16
    vrndscaleps zmm25, zmm27, 1
    vrndscaleps zmm11, zmm3, 1
    vrndscaleps zmm6, zmm16, 1
    vaddps zmm14, zmm25, zmm28
    vaddps zmm10, zmm11, zmm28
    vaddps zmm31, zmm6, zmm28
    vsubps zmm25, zmm27, zmm25
    vmulps zmm27, zmm25, zmm25
    vmulps zmm25, zmm23, zmm25
    vsubps zmm25, zmm21, zmm25
    vmulps zmm25, zmm27, zmm25
    vsubps zmm11, zmm3, zmm11
    vmulps zmm3, zmm11, zmm11
    vmulps zmm11, zmm23, zmm11
    vsubps zmm11, zmm21, zmm11
    vmulps zmm11, zmm3, zmm11
    vsubps zmm6, zmm16, zmm6
    vmulps zmm16, zmm6, zmm6
    vmulps zmm6, zmm23, zmm6
    vsubps zmm6, zmm21, zmm6
    vmulps zmm6, zmm16, zmm6
    vpmulld zmm14, zmm14, zmm24
    vpmulld zmm10, zmm10, zmm22
    vpmulld zmm31, zmm31, zmm2
    vpaddd zmm14, zmm14, zmm4
    vpaddd zmm31, zmm10, zmm31
    vpaddd zmm31, zmm14, zmm31
    vpaddd zmm14, zmm31, zmm24
    vpaddd zmm10, zmm31, zmm22
    vpaddd zmm16, zmm31, zmm1
    vpsrld zmm3, zmm31, 15
    vpsrld zmm27, zmm14, 15
    vpsrld zmm8, zmm10, 15
    vpsrld zmm29, zmm16, 15
    vpxord zmm3, zmm31, zmm3
    vpxord zmm27, zmm14, zmm27
    vpxord zmm8, zmm10, zmm8
    vpxord zmm29, zmm16, zmm29
    vpmulld zmm3, zmm3, zmm20
    vpmulld zmm27, zmm27, zmm20
    vpmulld zmm8, zmm8, zmm20
    vpmulld zmm29, zmm29, zmm20
    vcvtdq2ps zmm3, zmm3
    vcvtdq2ps zmm27, zmm27
    vcvtdq2ps zmm8, zmm8
    vcvtdq2ps zmm29, zmm29
    vsubps zmm27, zmm27, zmm3
    vmulps zmm27, zmm27, zmm25
    vaddps zmm27, zmm3, zmm27
    vsubps zmm29, zmm29, zmm8
    vmulps zmm29, zmm29, zmm25
    vaddps zmm29, zmm8, zmm29
    vsubps zmm29, zmm29, zmm27
    vmulps zmm29, zmm29, zmm11
    vaddps zmm29, zmm27, zmm29
    vpaddd zmm27, zmm31, zmm2
    vpaddd zmm8, zmm31, zmm15
    vpaddd zmm3, zmm31, zmm30
    vpaddd zmm31, zmm31, zmm13
    vpsrld zmm16, zmm27, 15
    vpsrld zmm10, zmm8, 15
    vpsrld zmm14, zmm3, 15
    vpsrld zmm17, zmm31, 15
    vpxord zmm16, zmm27, zmm16
    vpxord zmm10, zmm8, zmm10
    vpxord zmm14, zmm3, zmm14
    vpxord zmm17, zmm31, zmm17
    vpmulld zmm16, zmm16, zmm20
    vpmulld zmm10, zmm10, zmm20
    vpmulld zmm14, zmm14, zmm20
    vpmulld zmm17, zmm17, zmm20
    vcvtdq2ps zmm16, zmm16
    vcvtdq2ps zmm10, zmm10
    vcvtdq2ps zmm14, zmm14
    vcvtdq2ps zmm17, zmm17
    vsubps zmm10, zmm10, zmm16
    vmulps zmm10, zmm10, zmm25
    vaddps zmm10, zmm16, zmm10
    vsubps zmm17, zmm17, zmm14
    vmulps zmm25, zmm17, zmm25
    vaddps zmm25, zmm14, zmm25
    vsubps zmm25, zmm25, zmm10
    vmulps zmm11, zmm25, zmm11
    vaddps zmm11, zmm10, zmm11
    vsubps zmm11, zmm11, zmm29
    vmulps zmm6, zmm11, zmm6
    vaddps zmm6, zmm29, zmm6
    vmulps zmm6, zmm6, zmm12
    vmulps zmm0, zmm0, zmm26
    vmulps zmm9, zmm9, zmm26
    vmulps zmm19, zmm19, zmm26
    vbroadcastss zmm29, DWORD PTR [rip+.Lskyasm2_orbital_G82]
    vmulps zmm11, zmm6, zmm29
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G149]
    vmulps zmm25, zmm6, zmm10
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_orbital_G182]
    vmulps zmm17, zmm6, zmm14
    vaddps zmm11, zmm0, zmm11
    vaddps zmm25, zmm9, zmm25
    vaddps zmm17, zmm19, zmm17
    vrndscaleps zmm19, zmm11, 1
    vrndscaleps zmm9, zmm25, 1
    vrndscaleps zmm0, zmm17, 1
    vaddps zmm16, zmm19, zmm28
    vaddps zmm31, zmm9, zmm28
    vaddps zmm3, zmm0, zmm28
    vsubps zmm19, zmm11, zmm19
    vmulps zmm11, zmm19, zmm19
    vmulps zmm19, zmm23, zmm19
    vsubps zmm19, zmm21, zmm19
    vmulps zmm19, zmm11, zmm19
    vsubps zmm9, zmm25, zmm9
    vmulps zmm25, zmm9, zmm9
    vmulps zmm9, zmm23, zmm9
    vsubps zmm9, zmm21, zmm9
    vmulps zmm9, zmm25, zmm9
    vsubps zmm0, zmm17, zmm0
    vmulps zmm17, zmm0, zmm0
    vmulps zmm0, zmm23, zmm0
    vsubps zmm0, zmm21, zmm0
    vmulps zmm0, zmm17, zmm0
    vpmulld zmm16, zmm16, zmm24
    vpmulld zmm31, zmm31, zmm22
    vpmulld zmm3, zmm3, zmm2
    vpaddd zmm16, zmm16, zmm4
    vpaddd zmm3, zmm31, zmm3
    vpaddd zmm3, zmm16, zmm3
    vpaddd zmm16, zmm3, zmm24
    vpaddd zmm31, zmm3, zmm22
    vpaddd zmm17, zmm3, zmm1
    vpsrld zmm25, zmm3, 15
    vpsrld zmm11, zmm16, 15
    vpsrld zmm8, zmm31, 15
    vpsrld zmm27, zmm17, 15
    vpxord zmm25, zmm3, zmm25
    vpxord zmm11, zmm16, zmm11
    vpxord zmm8, zmm31, zmm8
    vpxord zmm27, zmm17, zmm27
    vpmulld zmm25, zmm25, zmm20
    vpmulld zmm11, zmm11, zmm20
    vpmulld zmm8, zmm8, zmm20
    vpmulld zmm27, zmm27, zmm20
    vcvtdq2ps zmm25, zmm25
    vcvtdq2ps zmm11, zmm11
    vcvtdq2ps zmm8, zmm8
    vcvtdq2ps zmm27, zmm27
    vsubps zmm11, zmm11, zmm25
    vmulps zmm11, zmm11, zmm19
    vaddps zmm11, zmm25, zmm11
    vsubps zmm27, zmm27, zmm8
    vmulps zmm27, zmm27, zmm19
    vaddps zmm27, zmm8, zmm27
    vsubps zmm27, zmm27, zmm11
    vmulps zmm27, zmm27, zmm9
    vaddps zmm27, zmm11, zmm27
    vpaddd zmm11, zmm3, zmm2
    vpaddd zmm8, zmm3, zmm15
    vpaddd zmm25, zmm3, zmm30
    vpaddd zmm3, zmm3, zmm13
    vpsrld zmm17, zmm11, 15
    vpsrld zmm31, zmm8, 15
    vpsrld zmm16, zmm25, 15
    vpsrld zmm14, zmm3, 15
    vpxord zmm17, zmm11, zmm17
    vpxord zmm31, zmm8, zmm31
    vpxord zmm16, zmm25, zmm16
    vpxord zmm14, zmm3, zmm14
    vpmulld zmm17, zmm17, zmm20
    vpmulld zmm31, zmm31, zmm20
    vpmulld zmm16, zmm16, zmm20
    vpmulld zmm14, zmm14, zmm20
    vcvtdq2ps zmm17, zmm17
    vcvtdq2ps zmm31, zmm31
    vcvtdq2ps zmm16, zmm16
    vcvtdq2ps zmm14, zmm14
    vsubps zmm31, zmm31, zmm17
    vmulps zmm31, zmm31, zmm19
    vaddps zmm31, zmm17, zmm31
    vsubps zmm14, zmm14, zmm16
    vmulps zmm19, zmm14, zmm19
    vaddps zmm19, zmm16, zmm19
    vsubps zmm19, zmm19, zmm31
    vmulps zmm9, zmm19, zmm9
    vaddps zmm9, zmm31, zmm9
    vsubps zmm9, zmm9, zmm27
    vmulps zmm0, zmm9, zmm0
    vaddps zmm0, zmm27, zmm0
    vmulps zmm0, zmm0, zmm12
    vmulps zmm27, zmm7, zmm6
    vmulps zmm9, zmm18, zmm0
    vaddps zmm9, zmm27, zmm9
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_orbital_G87]
    vaddps zmm9, zmm9, zmm27
    vmovups zmm31, [r8+896]
    vsubps zmm19, zmm5, zmm31
    vsubps zmm9, zmm19, zmm9
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_orbital_G196]
    vsubps zmm9, zmm9, zmm19
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_orbital_G197]
    vmulps zmm9, zmm9, zmm16
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_orbital_G18]
    vmaxps zmm9, zmm9, zmm14
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G22]
    vminps zmm9, zmm9, zmm17
    vmulps zmm3, zmm9, zmm9
    vmulps zmm9, zmm23, zmm9
    vsubps zmm9, zmm21, zmm9
    vmulps zmm9, zmm3, zmm9
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G198]
    vmulps zmm6, zmm3, zmm6
    vbroadcastss zmm25, DWORD PTR [rip+.Lskyasm2_orbital_G199]
    vaddps zmm6, zmm25, zmm6
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G200]
    vmulps zmm0, zmm8, zmm0
    vaddps zmm0, zmm6, zmm0
    vmulps zmm0, zmm9, zmm0
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G201]
    vsubps zmm5, zmm5, zmm9
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G202]
    vmulps zmm5, zmm5, zmm6
    vmaxps zmm5, zmm5, zmm14
    vminps zmm5, zmm5, zmm17
    vmulps zmm11, zmm5, zmm5
    vmulps zmm5, zmm23, zmm5
    vsubps zmm5, zmm21, zmm5
    vmulps zmm5, zmm11, zmm5
    vaddps zmm5, zmm0, zmm5
    vbroadcastss zmm0, DWORD PTR [rcx+24]
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G262]
    vmulps zmm0, zmm0, zmm11
    vbroadcastss zmm6, DWORD PTR [rcx+28]
    vmulps zmm6, zmm6, zmm11
    vbroadcastss zmm9, DWORD PTR [rcx+32]
    vmulps zmm11, zmm9, zmm11
    vmovups zmm9, [r8+1920]
    vaddps zmm0, zmm9, zmm0
    vmovups zmm9, [r8+1984]
    vaddps zmm6, zmm9, zmm6
    vmovups zmm9, [r8+2048]
    vaddps zmm11, zmm9, zmm11
    vmulps zmm9, zmm0, zmm0
    vmulps zmm8, zmm6, zmm6
    vaddps zmm8, zmm9, zmm8
    vmulps zmm9, zmm11, zmm11
    vaddps zmm9, zmm8, zmm9
    vmaxps zmm9, zmm9, zmm14
    vsqrtps zmm9, zmm9
    vsubps zmm9, zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G4]{1to16}
    vbroadcastss zmm8, DWORD PTR [rcx+60]
    vmulps zmm8, zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G175]{1to16}
    vbroadcastss zmm25, DWORD PTR [rip+.Lskyasm2_orbital_G176]
    vmulps zmm25, zmm9, zmm25
    vaddps zmm25, zmm8, zmm25
    vmovups zmm8, [r8+320]
    vmulps zmm8, zmm8, zmm25
    vmovups zmm3, [r8+384]
    vmulps zmm3, zmm3, zmm25
    vmovups zmm17, [r8+448]
    vmulps zmm25, zmm17, zmm25
    vaddps zmm8, zmm0, zmm8
    vaddps zmm3, zmm6, zmm3
    vaddps zmm25, zmm11, zmm25
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G177]
    vmulps zmm8, zmm8, zmm11
    vmulps zmm3, zmm3, zmm11
    vmulps zmm11, zmm25, zmm11
    vaddps zmm25, zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G178]{1to16}
    vaddps zmm6, zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G179]{1to16}
    vaddps zmm0, zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G180]{1to16}
    vrndscaleps zmm17, zmm25, 1
    vrndscaleps zmm14, zmm6, 1
    vrndscaleps zmm16, zmm0, 1
    vaddps zmm19, zmm17, zmm28
    vaddps zmm31, zmm14, zmm28
    vaddps zmm27, zmm16, zmm28
    vsubps zmm17, zmm25, zmm17
    vmulps zmm25, zmm17, zmm17
    vmulps zmm17, zmm23, zmm17
    vsubps zmm17, zmm21, zmm17
    vmulps zmm17, zmm25, zmm17
    vsubps zmm14, zmm6, zmm14
    vmulps zmm6, zmm14, zmm14
    vmulps zmm14, zmm23, zmm14
    vsubps zmm14, zmm21, zmm14
    vmulps zmm14, zmm6, zmm14
    vsubps zmm16, zmm0, zmm16
    vmulps zmm0, zmm16, zmm16
    vmulps zmm16, zmm23, zmm16
    vsubps zmm16, zmm21, zmm16
    vmulps zmm16, zmm0, zmm16
    vpmulld zmm19, zmm19, zmm24
    vpmulld zmm31, zmm31, zmm22
    vpmulld zmm27, zmm27, zmm2
    vpaddd zmm19, zmm19, zmm4
    vpaddd zmm27, zmm31, zmm27
    vpaddd zmm27, zmm19, zmm27
    vpaddd zmm19, zmm27, zmm24
    vpaddd zmm31, zmm27, zmm22
    vpaddd zmm0, zmm27, zmm1
    vpsrld zmm6, zmm27, 15
    vpsrld zmm25, zmm19, 15
    vpsrld zmm18, zmm31, 15
    vpsrld zmm7, zmm0, 15
    vpxord zmm6, zmm27, zmm6
    vpxord zmm25, zmm19, zmm25
    vpxord zmm18, zmm31, zmm18
    vpxord zmm7, zmm0, zmm7
    vpmulld zmm6, zmm6, zmm20
    vpmulld zmm25, zmm25, zmm20
    vpmulld zmm18, zmm18, zmm20
    vpmulld zmm7, zmm7, zmm20
    vcvtdq2ps zmm6, zmm6
    vcvtdq2ps zmm25, zmm25
    vcvtdq2ps zmm18, zmm18
    vcvtdq2ps zmm7, zmm7
    vsubps zmm25, zmm25, zmm6
    vmulps zmm25, zmm25, zmm17
    vaddps zmm25, zmm6, zmm25
    vsubps zmm7, zmm7, zmm18
    vmulps zmm7, zmm7, zmm17
    vaddps zmm7, zmm18, zmm7
    vsubps zmm7, zmm7, zmm25
    vmulps zmm7, zmm7, zmm14
    vaddps zmm7, zmm25, zmm7
    vpaddd zmm25, zmm27, zmm2
    vpaddd zmm18, zmm27, zmm15
    vpaddd zmm6, zmm27, zmm30
    vpaddd zmm27, zmm27, zmm13
    vpsrld zmm0, zmm25, 15
    vpsrld zmm31, zmm18, 15
    vpsrld zmm19, zmm6, 15
    vpsrld zmm13, zmm27, 15
    vpxord zmm0, zmm25, zmm0
    vpxord zmm31, zmm18, zmm31
    vpxord zmm19, zmm6, zmm19
    vpxord zmm13, zmm27, zmm13
    vpmulld zmm0, zmm0, zmm20
    vpmulld zmm31, zmm31, zmm20
    vpmulld zmm19, zmm19, zmm20
    vpmulld zmm13, zmm13, zmm20
    vcvtdq2ps zmm0, zmm0
    vcvtdq2ps zmm31, zmm31
    vcvtdq2ps zmm19, zmm19
    vcvtdq2ps zmm13, zmm13
    vsubps zmm31, zmm31, zmm0
    vmulps zmm31, zmm31, zmm17
    vaddps zmm31, zmm0, zmm31
    vsubps zmm13, zmm13, zmm19
    vmulps zmm17, zmm13, zmm17
    vaddps zmm17, zmm19, zmm17
    vsubps zmm17, zmm17, zmm31
    vmulps zmm14, zmm17, zmm14
    vaddps zmm14, zmm31, zmm14
    vsubps zmm14, zmm14, zmm7
    vmulps zmm16, zmm14, zmm16
    vaddps zmm16, zmm7, zmm16
    vmulps zmm16, zmm16, zmm12
    vmulps zmm11, zmm11, zmm26
    vmulps zmm8, zmm8, zmm26
    vmulps zmm26, zmm3, zmm26
    vmulps zmm29, zmm16, zmm29
    vmulps zmm10, zmm16, zmm10
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G182]
    vmulps zmm7, zmm16, zmm3
    vaddps zmm29, zmm11, zmm29
    vaddps zmm10, zmm8, zmm10
    vaddps zmm7, zmm26, zmm7
    vrndscaleps zmm26, zmm29, 1
    vrndscaleps zmm8, zmm10, 1
    vrndscaleps zmm11, zmm7, 1
    vaddps zmm14, zmm26, zmm28
    vaddps zmm31, zmm8, zmm28
    vaddps zmm28, zmm11, zmm28
    vsubps zmm26, zmm29, zmm26
    vmulps zmm29, zmm26, zmm26
    vmulps zmm26, zmm23, zmm26
    vsubps zmm26, zmm21, zmm26
    vmulps zmm26, zmm29, zmm26
    vsubps zmm8, zmm10, zmm8
    vmulps zmm10, zmm8, zmm8
    vmulps zmm8, zmm23, zmm8
    vsubps zmm8, zmm21, zmm8
    vmulps zmm8, zmm10, zmm8
    vsubps zmm11, zmm7, zmm11
    vmulps zmm7, zmm11, zmm11
    vmulps zmm11, zmm23, zmm11
    vsubps zmm11, zmm21, zmm11
    vmulps zmm11, zmm7, zmm11
    vpmulld zmm14, zmm14, zmm24
    vpmulld zmm31, zmm31, zmm22
    vpmulld zmm28, zmm28, zmm2
    vpaddd zmm4, zmm14, zmm4
    vpaddd zmm28, zmm31, zmm28
    vpaddd zmm28, zmm4, zmm28
    vpaddd zmm24, zmm28, zmm24
    vpaddd zmm22, zmm28, zmm22
    vpaddd zmm1, zmm28, zmm1
    vpsrld zmm4, zmm28, 15
    vpsrld zmm31, zmm24, 15
    vpsrld zmm14, zmm22, 15
    vpsrld zmm7, zmm1, 15
    vpxord zmm4, zmm28, zmm4
    vpxord zmm31, zmm24, zmm31
    vpxord zmm14, zmm22, zmm14
    vpxord zmm7, zmm1, zmm7
    vpmulld zmm4, zmm4, zmm20
    vpmulld zmm31, zmm31, zmm20
    vpmulld zmm14, zmm14, zmm20
    vpmulld zmm7, zmm7, zmm20
    vcvtdq2ps zmm4, zmm4
    vcvtdq2ps zmm31, zmm31
    vcvtdq2ps zmm14, zmm14
    vcvtdq2ps zmm7, zmm7
    vsubps zmm31, zmm31, zmm4
    vmulps zmm31, zmm31, zmm26
    vaddps zmm31, zmm4, zmm31
    vsubps zmm7, zmm7, zmm14
    vmulps zmm7, zmm7, zmm26
    vaddps zmm7, zmm14, zmm7
    vsubps zmm7, zmm7, zmm31
    vmulps zmm7, zmm7, zmm8
    vaddps zmm7, zmm31, zmm7
    vpaddd zmm2, zmm28, zmm2
    vpaddd zmm15, zmm28, zmm15
    vpaddd zmm30, zmm28, zmm30
    vpaddd zmm28, zmm28, DWORD PTR [rip+.Lskyasm2_orbital_G71]{1to16}
    vpsrld zmm31, zmm2, 15
    vpsrld zmm14, zmm15, 15
    vpsrld zmm4, zmm30, 15
    vpsrld zmm1, zmm28, 15
    vpxord zmm31, zmm2, zmm31
    vpxord zmm14, zmm15, zmm14
    vpxord zmm4, zmm30, zmm4
    vpxord zmm1, zmm28, zmm1
    vpmulld zmm31, zmm31, zmm20
    vpmulld zmm14, zmm14, zmm20
    vpmulld zmm4, zmm4, zmm20
    vpmulld zmm20, zmm1, zmm20
    vcvtdq2ps zmm31, zmm31
    vcvtdq2ps zmm14, zmm14
    vcvtdq2ps zmm4, zmm4
    vcvtdq2ps zmm20, zmm20
    vsubps zmm14, zmm14, zmm31
    vmulps zmm14, zmm14, zmm26
    vaddps zmm14, zmm31, zmm14
    vsubps zmm20, zmm20, zmm4
    vmulps zmm26, zmm20, zmm26
    vaddps zmm26, zmm4, zmm26
    vsubps zmm26, zmm26, zmm14
    vmulps zmm8, zmm26, zmm8
    vaddps zmm8, zmm14, zmm8
    vsubps zmm8, zmm8, zmm7
    vmulps zmm11, zmm8, zmm11
    vaddps zmm11, zmm7, zmm11
    vmulps zmm12, zmm11, zmm12
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G183]
    vmulps zmm11, zmm11, zmm16
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G184]
    vmulps zmm7, zmm7, zmm12
    vaddps zmm7, zmm11, zmm7
    vaddps zmm7, zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G87]{1to16}
    vsubps zmm11, zmm9, [r8+896]
    vsubps zmm7, zmm11, zmm7
    vsubps zmm7, zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G196]{1to16}
    vmulps zmm7, zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G197]{1to16}
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_orbital_G18]
    vmaxps zmm7, zmm7, zmm11
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G22]
    vminps zmm7, zmm7, zmm8
    vmulps zmm14, zmm7, zmm7
    vmulps zmm7, zmm23, zmm7
    vsubps zmm7, zmm21, zmm7
    vmulps zmm7, zmm14, zmm7
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_orbital_G198]
    vmulps zmm16, zmm14, zmm16
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_orbital_G199]
    vaddps zmm16, zmm14, zmm16
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_orbital_G200]
    vmulps zmm12, zmm14, zmm12
    vaddps zmm12, zmm16, zmm12
    vmulps zmm12, zmm7, zmm12
    vsubps zmm9, zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G201]{1to16}
    vmulps zmm9, zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G202]{1to16}
    vmaxps zmm9, zmm9, zmm11
    vminps zmm9, zmm9, zmm8
    vmulps zmm7, zmm9, zmm9
    vmulps zmm9, zmm23, zmm9
    vsubps zmm9, zmm21, zmm9
    vmulps zmm9, zmm7, zmm9
    vaddps zmm9, zmm12, zmm9
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_orbital_G263]
    vmovaps zmm7, [r8+.Lskyasm2_orbital_Gspill+0]
    vmulps zmm12, zmm12, zmm7
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_orbital_G264]
    vmulps zmm16, zmm16, zmm5
    vaddps zmm16, zmm12, zmm16
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_orbital_G265]
    vmulps zmm12, zmm12, zmm9
    vaddps zmm12, zmm16, zmm12
    vmaxps zmm12, zmm12, zmm11
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_orbital_G219]
    vmulps zmm26, zmm12, zmm16
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_orbital_G76]
    vaddps zmm26, zmm4, zmm26
    vmulps zmm26, zmm12, zmm26
    vaddps zmm26, zmm8, zmm26
    vmulps zmm26, zmm12, zmm26
    vaddps zmm26, zmm8, zmm26
    vdivps zmm26, zmm8, zmm26
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_orbital_G266]
    vmulps zmm7, zmm12, zmm7
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_orbital_G80]
    vmulps zmm5, zmm12, zmm5
    vaddps zmm5, zmm7, zmm5
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G267]
    vmulps zmm9, zmm7, zmm9
    vaddps zmm9, zmm5, zmm9
    vmaxps zmm9, zmm9, zmm11
    vmulps zmm5, zmm9, zmm16
    vaddps zmm5, zmm4, zmm5
    vmulps zmm5, zmm9, zmm5
    vaddps zmm5, zmm8, zmm5
    vmulps zmm5, zmm9, zmm5
    vaddps zmm5, zmm8, zmm5
    vdivps zmm5, zmm8, zmm5
    /* Direct, diffuse and deep light, including ring eclipse. */
    vmovups zmm9, [r8+2176]
    vsubps zmm7, zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G237]{1to16}
    vmulps zmm7, zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G268]{1to16}
    vmaxps zmm7, zmm7, zmm11
    vminps zmm7, zmm7, zmm8
    vmulps zmm20, zmm7, zmm7
    vmulps zmm7, zmm23, zmm7
    vsubps zmm7, zmm21, zmm7
    vmulps zmm7, zmm20, zmm7
    vmovups zmm20, [r8+2112]
    vsubps zmm31, zmm20, DWORD PTR [rip+.Lskyasm2_orbital_G143]{1to16}
    vmulps zmm31, zmm31, DWORD PTR [rip+.Lskyasm2_orbital_G238]{1to16}
    vmaxps zmm31, zmm31, zmm11
    vminps zmm31, zmm31, zmm8
    vmulps zmm1, zmm31, zmm31
    vmulps zmm31, zmm23, zmm31
    vsubps zmm31, zmm21, zmm31
    vmulps zmm31, zmm1, zmm31
    vsubps zmm1, zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G239]{1to16}
    vmulps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G240]{1to16}
    vmaxps zmm1, zmm1, zmm11
    vminps zmm1, zmm1, zmm8
    vmulps zmm28, zmm1, zmm1
    vmulps zmm1, zmm23, zmm1
    vsubps zmm1, zmm21, zmm1
    vmulps zmm1, zmm28, zmm1
    vsubps zmm28, zmm9, DWORD PTR [rip+.Lskyasm2_orbital_G269]{1to16}
    vmulps zmm28, zmm28, DWORD PTR [rip+.Lskyasm2_orbital_G270]{1to16}
    vmaxps zmm28, zmm28, zmm11
    vminps zmm28, zmm28, zmm8
    vmulps zmm30, zmm28, zmm28
    vmulps zmm28, zmm23, zmm28
    vsubps zmm28, zmm21, zmm28
    vmulps zmm28, zmm30, zmm28
    vsubps zmm20, zmm20, DWORD PTR [rip+.Lskyasm2_orbital_G210]{1to16}
    vmulps zmm20, zmm20, DWORD PTR [rip+.Lskyasm2_orbital_G271]{1to16}
    vmaxps zmm20, zmm20, zmm11
    vminps zmm20, zmm20, zmm8
    vmulps zmm30, zmm20, zmm20
    vmulps zmm20, zmm23, zmm20
    vsubps zmm20, zmm21, zmm20
    vmulps zmm20, zmm30, zmm20
    vmovups zmm30, [r8+3136]
    vsubps zmm30, zmm30, DWORD PTR [rip+.Lskyasm2_orbital_G272]{1to16}
    vmulps zmm30, zmm30, DWORD PTR [rip+.Lskyasm2_orbital_G273]{1to16}
    vmaxps zmm30, zmm30, zmm11
    vminps zmm30, zmm30, zmm8
    vmulps zmm15, zmm30, zmm30
    vmulps zmm30, zmm23, zmm30
    vsubps zmm30, zmm21, zmm30
    vmulps zmm30, zmm15, zmm30
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_orbital_G274]
    vmovups zmm21, [r8+1280]
    vsubps zmm15, zmm15, zmm21
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_orbital_G275]
    vdivps zmm15, zmm23, zmm15
    vmulps zmm21, zmm21, zmm21
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_orbital_G276]
    vmulps zmm21, zmm23, zmm21
    vaddps zmm21, zmm15, zmm21
    vmaxps zmm9, zmm9, zmm11
    vminps zmm9, zmm9, zmm8
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_orbital_G277]
    vmulps zmm9, zmm15, zmm9
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_orbital_G9]
    vaddps zmm9, zmm15, zmm9
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_orbital_G284]
    vmulps zmm23, zmm23, zmm28
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G285]
    vmulps zmm2, zmm2, zmm28
    vbroadcastss zmm22, DWORD PTR [rip+.Lskyasm2_orbital_G286]
    vmulps zmm28, zmm22, zmm28
    vbroadcastss zmm22, DWORD PTR [rip+.Lskyasm2_orbital_G278]
    vaddps zmm23, zmm22, zmm23
    vbroadcastss zmm22, DWORD PTR [rip+.Lskyasm2_orbital_G279]
    vaddps zmm2, zmm22, zmm2
    vbroadcastss zmm22, DWORD PTR [rip+.Lskyasm2_orbital_G280]
    vaddps zmm28, zmm22, zmm28
    vbroadcastss zmm22, DWORD PTR [rip+.Lskyasm2_orbital_G241]
    vmovups zmm24, [r8+704]
    vsubps zmm22, zmm22, zmm24
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_orbital_G242]
    vmovups zmm29, [r8+768]
    vsubps zmm10, zmm10, zmm29
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G243]
    vmovups zmm19, [r8+832]
    vsubps zmm17, zmm17, zmm19
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_orbital_G244]
    vmulps zmm22, zmm22, zmm13
    vmulps zmm10, zmm10, zmm13
    vmulps zmm13, zmm17, zmm13
    vaddps zmm22, zmm24, zmm22
    vaddps zmm10, zmm29, zmm10
    vaddps zmm13, zmm19, zmm13
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_orbital_G245]
    vmovups zmm29, [r8+3264]
    vmulps zmm19, zmm19, zmm29
    vbroadcastss zmm24, DWORD PTR [rip+.Lskyasm2_orbital_G246]
    vaddps zmm19, zmm24, zmm19
    vmulps zmm22, zmm22, zmm19
    vmulps zmm10, zmm10, zmm19
    vmulps zmm19, zmm13, zmm19
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_orbital_G290]
    vmulps zmm13, zmm13, zmm29
    vaddps zmm13, zmm14, zmm13
    vmulps zmm13, zmm20, zmm13
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_orbital_G287]
    vsubps zmm14, zmm14, zmm22
    vbroadcastss zmm24, DWORD PTR [rip+.Lskyasm2_orbital_G288]
    vsubps zmm24, zmm24, zmm10
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G289]
    vsubps zmm17, zmm17, zmm19
    vmulps zmm14, zmm14, zmm13
    vmulps zmm24, zmm24, zmm13
    vmulps zmm13, zmm17, zmm13
    vaddps zmm14, zmm22, zmm14
    vaddps zmm24, zmm10, zmm24
    vaddps zmm13, zmm19, zmm13
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G295]
    vmulps zmm17, zmm17, zmm20
    vbroadcastss zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G296]
    vmulps zmm0, zmm0, zmm20
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_orbital_G297]
    vmulps zmm20, zmm27, zmm20
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_orbital_G291]
    vaddps zmm17, zmm27, zmm17
    vaddps zmm0, zmm12, zmm0
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_orbital_G292]
    vaddps zmm20, zmm12, zmm20
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_orbital_G298]
    vmulps zmm12, zmm12, zmm5
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_orbital_G299]
    vaddps zmm12, zmm27, zmm12
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_orbital_G300]
    vmulps zmm6, zmm27, zmm9
    vbroadcastss zmm18, DWORD PTR [rip+.Lskyasm2_orbital_G203]
    vaddps zmm6, zmm18, zmm6
    vmulps zmm6, zmm12, zmm6
    vmulps zmm21, zmm21, zmm26
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_orbital_G301]
    vmulps zmm30, zmm12, zmm30
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_orbital_G176]
    vaddps zmm30, zmm12, zmm30
    vmulps zmm30, zmm21, zmm30
    vbroadcastss zmm21, DWORD PTR [rip+.Lskyasm2_orbital_G302]
    vmulps zmm26, zmm21, zmm26
    vbroadcastss zmm21, DWORD PTR [rip+.Lskyasm2_orbital_G303]
    vaddps zmm26, zmm21, zmm26
    vmulps zmm26, zmm9, zmm26
    vaddps zmm30, zmm26, zmm30
    vmulps zmm23, zmm23, zmm30
    vmulps zmm2, zmm2, zmm30
    vmulps zmm30, zmm28, zmm30
    vmulps zmm17, zmm17, zmm6
    vmulps zmm0, zmm0, zmm6
    vmulps zmm6, zmm20, zmm6
    vaddps zmm17, zmm23, zmm17
    vaddps zmm0, zmm2, zmm0
    vaddps zmm6, zmm30, zmm6
    vmulps zmm17, zmm14, zmm17
    vmulps zmm0, zmm24, zmm0
    vmulps zmm6, zmm13, zmm6
    vmulps zmm5, zmm27, zmm5
    vaddps zmm5, zmm3, zmm5
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G304]
    vmulps zmm3, zmm3, zmm5
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_orbital_G305]
    vmulps zmm27, zmm27, zmm5
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_orbital_G306]
    vmulps zmm5, zmm13, zmm5
    vaddps zmm3, zmm17, zmm3
    vaddps zmm27, zmm0, zmm27
    vaddps zmm5, zmm6, zmm5
    vmulps zmm3, zmm3, zmm7
    vmulps zmm27, zmm27, zmm7
    vmulps zmm7, zmm5, zmm7
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G307]
    vmulps zmm5, zmm5, [rdi+512]
    vsubps zmm5, zmm8, zmm5
    vmulps zmm3, zmm3, zmm5
    vmulps zmm27, zmm27, zmm5
    vmulps zmm5, zmm7, zmm5
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G253]
    vmulps zmm7, zmm7, [r8+1152]
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G254]
    vmulps zmm6, zmm6, [r8+1024]
    vaddps zmm6, zmm7, zmm6
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G255]
    vmulps zmm7, zmm7, zmm6
    vbroadcastss zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G256]
    vmulps zmm0, zmm0, zmm6
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G257]
    vmulps zmm6, zmm17, zmm6
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G247]
    vaddps zmm7, zmm17, zmm7
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G248]
    vaddps zmm0, zmm17, zmm0
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G249]
    vaddps zmm6, zmm17, zmm6
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_orbital_G258]
    vmulps zmm29, zmm17, zmm29
    vaddps zmm29, zmm15, zmm29
    vmulps zmm7, zmm7, zmm29
    vmulps zmm0, zmm0, zmm29
    vmulps zmm29, zmm6, zmm29
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G259]
    vmulps zmm1, zmm6, zmm1
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G108]
    vaddps zmm1, zmm6, zmm1
    vmulps zmm22, zmm22, zmm1
    vmulps zmm10, zmm10, zmm1
    vmulps zmm1, zmm19, zmm1
    vaddps zmm22, zmm3, zmm22
    vaddps zmm10, zmm27, zmm10
    vaddps zmm1, zmm5, zmm1
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G260]
    vmulps zmm5, zmm5, zmm31
    vsubps zmm5, zmm8, zmm5
    vmulps zmm22, zmm22, zmm5
    vmulps zmm10, zmm10, zmm5
    vmulps zmm5, zmm1, zmm5
    vmulps zmm7, zmm7, zmm31
    vmulps zmm0, zmm0, zmm31
    vmulps zmm31, zmm29, zmm31
    vaddps zmm7, zmm22, zmm7
    vaddps zmm0, zmm10, zmm0
    vaddps zmm31, zmm5, zmm31
    vmovups zmm5, [r8+3328]
    vmulps zmm5, zmm5, [r8+3200]
    vmulps zmm5, zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G261]{1to16}
    vmaxps zmm11, zmm5, zmm11
    vmulps zmm16, zmm11, zmm16
    vaddps zmm16, zmm4, zmm16
    vmulps zmm16, zmm11, zmm16
    vaddps zmm16, zmm8, zmm16
    vmulps zmm16, zmm11, zmm16
    vaddps zmm16, zmm8, zmm16
    vdivps zmm16, zmm8, zmm16
    vblendmps zmm16{k3}, zmm8, zmm16
    vsubps zmm8, zmm8, zmm16
    vmovups zmm11, [r8+1792]
    vmulps zmm8, zmm11, zmm8
    vmulps zmm7, zmm7, zmm8
    vmulps zmm0, zmm0, zmm8
    vmulps zmm31, zmm31, zmm8
    vmovups zmm4, [r8+1600]
    vaddps zmm7, zmm4, zmm7
    vmovups zmm4, [r8+1664]
    vaddps zmm0, zmm4, zmm0
    vmovups zmm4, [r8+1728]
    vaddps zmm31, zmm4, zmm31
    vmovaps [r8+1600], zmm7
    vmovaps [r8+1664], zmm0
    vmovaps [r8+1728], zmm31
    vmovups zmm31, [r8+1856]
    vaddps zmm8, zmm31, zmm8
    vmovaps [r8+1856], zmm8
    vmulps zmm16, zmm11, zmm16
    vmovaps [r8+1792], zmm16
.Lskyasm2_orbital_giant_next:
    vmovups zmm0, [r8+1408]
    vmovups zmm1, [r8+1536]
    vcmpps k4, zmm0, zmm1, 17
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_orbital_G298]
    vcmpps k5, zmm2, [r8+1856], 17
    kandw k4, k4, k5
    kandw k4, k4, k2
    vblendmps zmm1{k4}, zmm1, zmm0
    vmovaps [r8+1536], zmm1
    vaddps zmm0, zmm0, [r8+3328]
    vmovaps [r8+1408], zmm0
    dec eax
    jnz .Lskyasm2_orbital_giant_march
.Lskyasm2_orbital_giant_finish:
    /* Residual limb haze, brightness shoulder and background transmission. */
    vmovups zmm0, [r8+1472]
    vsubps zmm0, zmm0, [r8+1408]
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_orbital_G18]
    vmaxps zmm0, zmm1, zmm0
    vmulps zmm0, zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G73]{1to16}
    vmaxps zmm0, zmm0, zmm1
    vmulps zmm2, zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G219]{1to16}
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G76]
    vaddps zmm2, zmm3, zmm2
    vmulps zmm2, zmm0, zmm2
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_orbital_G22]
    vaddps zmm2, zmm3, zmm2
    vmulps zmm2, zmm0, zmm2
    vaddps zmm2, zmm3, zmm2
    vdivps zmm2, zmm3, zmm2
    vblendmps zmm2{k1}, zmm2, zmm1
    vbroadcastss zmm0, DWORD PTR [rip+.Lskyasm2_orbital_G313]
    vmovups zmm4, [r8+1216]
    vmulps zmm0, zmm0, zmm4
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_orbital_G314]
    vmulps zmm5, zmm5, zmm4
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G161]
    vmulps zmm4, zmm6, zmm4
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G308]
    vaddps zmm0, zmm6, zmm0
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G128]
    vaddps zmm5, zmm6, zmm5
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_orbital_G309]
    vaddps zmm4, zmm6, zmm4
    vsubps zmm2, zmm3, zmm2
    vmovups zmm6, [r8+1792]
    vmulps zmm2, zmm6, zmm2
    vmulps zmm0, zmm0, zmm2
    vmulps zmm5, zmm5, zmm2
    vmulps zmm4, zmm4, zmm2
    vmovups zmm6, [r8+1600]
    vaddps zmm0, zmm6, zmm0
    vmovups zmm6, [r8+1664]
    vaddps zmm5, zmm6, zmm5
    vmovups zmm6, [r8+1728]
    vaddps zmm4, zmm6, zmm4
    vmovups zmm6, [r8+1856]
    vaddps zmm2, zmm6, zmm2
    vmaxps zmm6, zmm5, zmm4
    vmaxps zmm6, zmm0, zmm6
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_orbital_G315]
    vsubps zmm6, zmm6, zmm7
    vmaxps zmm6, zmm1, zmm6
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_orbital_G316]
    vmulps zmm8, zmm8, zmm6
    vaddps zmm8, zmm3, zmm8
    vdivps zmm8, zmm6, zmm8
    vaddps zmm8, zmm7, zmm8
    vaddps zmm6, zmm7, zmm6
    vdivps zmm6, zmm8, zmm6
    vmulps zmm0, zmm0, zmm6
    vmulps zmm5, zmm5, zmm6
    vmulps zmm6, zmm4, zmm6
    vsubps zmm2, zmm3, zmm2
    vmaxps zmm1, zmm2, zmm1
    vminps zmm3, zmm1, zmm3
    vmovups zmm1, [rdi+256]
    vmulps zmm1, zmm1, zmm3
    vmovups zmm2, [rdi+320]
    vmulps zmm2, zmm2, zmm3
    vmovups zmm4, [rdi+384]
    vmulps zmm3, zmm4, zmm3
    vaddps zmm1, zmm0, zmm1
    vaddps zmm2, zmm5, zmm2
    vaddps zmm3, zmm6, zmm3
    vmovups [rsi+0], zmm1
    vmovups [rsi+64], zmm2
    vmovups [rsi+128], zmm3
    vmovups zmm3, [r8+1536]
    vmovups [rsi+192], zmm3
    jmp .Lskyasm2_orbital_giant_advance
.Lskyasm2_orbital_giant_miss:
    vmovups zmm0, [rdi+256]
    vmovups [rsi+0], zmm0
    vmovups zmm0, [rdi+320]
    vmovups [rsi+64], zmm0
    vmovups zmm0, [rdi+384]
    vmovups [rsi+128], zmm0
    vmovups zmm0, [rdi+448]
    vmovups [rsi+192], zmm0
.Lskyasm2_orbital_giant_advance:
    add rdi, 576
    add rsi, 256
    dec rdx
    jnz .Lskyasm2_orbital_giant_packet
    mov rsp, rbp
    pop rbp
    vzeroupper
.Lskyasm2_orbital_giant_done:
    ret
.size .Lskyasm2_orbital_giant16,.-.Lskyasm2_orbital_giant16
.section .rodata
.balign 64
.Lskyasm2_orbital_G0:
.long 0x42200000
.Lskyasm2_orbital_G1:
.long 0x3e22f983
.Lskyasm2_orbital_G2:
.long 0x3f000000
.Lskyasm2_orbital_G3:
.long 0x7fffffff
.Lskyasm2_orbital_G4:
.long 0x41800000
.Lskyasm2_orbital_G5:
.long 0x41000000
.Lskyasm2_orbital_G6:
.long 0x3e666666
.Lskyasm2_orbital_G7:
.long 0x3f466666
.Lskyasm2_orbital_G8:
.long 0x42ae0000
.Lskyasm2_orbital_G9:
.long 0x3ed1eb85
.Lskyasm2_orbital_G10:
.long 0x43030000
.Lskyasm2_orbital_G11:
.long 0x3ebd70a4
.Lskyasm2_orbital_G12:
.long 0x410ca8ca
.Lskyasm2_orbital_G13:
.long 0x416adcc5
.Lskyasm2_orbital_G14:
.long 0xbf034a46
.Lskyasm2_orbital_G15:
.long 0x3e85780e
.Lskyasm2_orbital_G16:
.long 0xbf516499
.Lskyasm2_orbital_G17:
.long 0x80000000
.Lskyasm2_orbital_G18:
.long 0x00000000
.Lskyasm2_orbital_G19:
.long 0x41100000
.Lskyasm2_orbital_G20:
.long 0x401ae148
.Lskyasm2_orbital_G21:
.long 0xbf41f07c
.Lskyasm2_orbital_G22:
.long 0x3f800000
.Lskyasm2_orbital_G23:
.long 0x40000000
.Lskyasm2_orbital_G24:
.long 0x40400000
.Lskyasm2_orbital_G25:
.long 0x370e9b39
.Lskyasm2_orbital_G26:
.long 0x3eb33333
.Lskyasm2_orbital_G27:
.long 0x3f8f5c29
.Lskyasm2_orbital_G28:
.long 0x3908509c
.Lskyasm2_orbital_G29:
.long 0x40af0a3d
.Lskyasm2_orbital_G30:
.long 0x3fc90fdb
.Lskyasm2_orbital_G31:
.long 0x3fe8f5c3
.Lskyasm2_orbital_G32:
.long 0x3f8b851f
.Lskyasm2_orbital_G33:
.long 0x3f90a3d7
.Lskyasm2_orbital_G34:
.long 0x3de8f5c3
.Lskyasm2_orbital_G35:
.long 0x3d8b851f
.Lskyasm2_orbital_G36:
.long 0xbe449d84
.Lskyasm2_orbital_G37:
.long 0xbeb69244
.Lskyasm2_orbital_G38:
.long 0xbf6a10db
.Lskyasm2_orbital_G39:
.long 0x3dc08312
.Lskyasm2_orbital_G40:
.long 0x3e4ccccd
.Lskyasm2_orbital_G41:
.long 0xc09d70a4
.Lskyasm2_orbital_G42:
.long 0x3356bf95
.Lskyasm2_orbital_G43:
.long 0xbeb9e0b7
.Lskyasm2_orbital_G44:
.long 0x3ee1028d
.Lskyasm2_orbital_G45:
.long 0xbf5255dd
.Lskyasm2_orbital_G46:
.long 0x3da7ef9e
.Lskyasm2_orbital_G47:
.long 0xc086b852
.Lskyasm2_orbital_G48:
.long 0x3f4429af
.Lskyasm2_orbital_G49:
.long 0x3e931f43
.Lskyasm2_orbital_G50:
.long 0x3f131f43
.Lskyasm2_orbital_G51:
.long 0x3e10624e
.Lskyasm2_orbital_G52:
.long 0xc04b851f
.Lskyasm2_orbital_G53:
.long 0x3e9f7590
.Lskyasm2_orbital_G54:
.long 0xbf040d5b
.Lskyasm2_orbital_G55:
.long 0x3f4c4ea1
.Lskyasm2_orbital_G56:
.long 0x3e353f7d
.Lskyasm2_orbital_G57:
.long 0x40a245a2
.Lskyasm2_orbital_G58:
.long 0x41300000
.Lskyasm2_orbital_G59:
.long 0x41400000
.Lskyasm2_orbital_G60:
.long 0x41500000
.Lskyasm2_orbital_G61:
.long 0x428e0000
.Lskyasm2_orbital_G62:
.long 0x4b400000
.Lskyasm2_orbital_G63:
.long 0x1dde90c9
.Lskyasm2_orbital_G64:
.long 0x43c42e4d
.Lskyasm2_orbital_G65:
.long 0x668b6e2f
.Lskyasm2_orbital_G66:
.long 0xdbd2b95f
.Lskyasm2_orbital_G67:
.long 0x61a2bf16
.Lskyasm2_orbital_G68:
.long 0x27d4eb2d
.Lskyasm2_orbital_G69:
.long 0x8469fef8
.Lskyasm2_orbital_G70:
.long 0xaa4f9c7c
.Lskyasm2_orbital_G71:
.long 0xc82e2d45
.Lskyasm2_orbital_G72:
.long 0x30000000
.Lskyasm2_orbital_G73:
.long 0x3ec28f5c
.Lskyasm2_orbital_G74:
.long 0x3f1eb852
.Lskyasm2_orbital_G75:
.long 0x42b20000
.Lskyasm2_orbital_G76:
.long 0x3ef5c28f
.Lskyasm2_orbital_G77:
.long 0x3f70a3d7
.Lskyasm2_orbital_G78:
.long 0x3ff70a3d
.Lskyasm2_orbital_G79:
.long 0x42580000
.Lskyasm2_orbital_G80:
.long 0x3ea8f5c3
.Lskyasm2_orbital_G81:
.long 0x4009999a
.Lskyasm2_orbital_G82:
.long 0x3f266666
.Lskyasm2_orbital_G83:
.long 0x3f028f5c
.Lskyasm2_orbital_G84:
.long 0x3c902de0
.Lskyasm2_orbital_G85:
.long 0x3c06594b
.Lskyasm2_orbital_G86:
.long 0x3b83126f
.Lskyasm2_orbital_G87:
.long 0x3b4b295f
.Lskyasm2_orbital_G88:
.long 0x42180000
.Lskyasm2_orbital_G89:
.long 0x3eb851ec
.Lskyasm2_orbital_G90:
.long 0x428c0000
.Lskyasm2_orbital_G91:
.long 0x3e6147ae
.Lskyasm2_orbital_G92:
.long 0x43310000
.Lskyasm2_orbital_G93:
.long 0x3e0f5c29
.Lskyasm2_orbital_G94:
.long 0x43bc0000
.Lskyasm2_orbital_G95:
.long 0x3db020c5
.Lskyasm2_orbital_G96:
.long 0x3ec83127
.Lskyasm2_orbital_G97:
.long 0x3e47ae14
.Lskyasm2_orbital_G98:
.long 0xbea3d70a
.Lskyasm2_orbital_G99:
.long 0x3f845e3f
.Lskyasm2_orbital_G100:
.long 0x3eeb851f
.Lskyasm2_orbital_G101:
.long 0x3d6147ae
.Lskyasm2_orbital_G102:
.long 0x3e1374bc
.Lskyasm2_orbital_G103:
.long 0x3db645a1
.Lskyasm2_orbital_G104:
.long 0x3c54fdf4
.Lskyasm2_orbital_G105:
.long 0x3c1ba5e3
.Lskyasm2_orbital_G106:
.long 0x3e849ba6
.Lskyasm2_orbital_G107:
.long 0x3df9db23
.Lskyasm2_orbital_G108:
.long 0x3dbc6a7f
.Lskyasm2_orbital_G109:
.long 0x3f7645a2
.Lskyasm2_orbital_G110:
.long 0x3f343958
.Lskyasm2_orbital_G111:
.long 0x3ee76c8b
.Lskyasm2_orbital_G112:
.long 0x3f33f7cf
.Lskyasm2_orbital_G113:
.long 0x3f14fdf4
.Lskyasm2_orbital_G114:
.long 0x3eb851eb
.Lskyasm2_orbital_G115:
.long 0x3f933333
.Lskyasm2_orbital_G116:
.long 0x3f8a9fbe
.Lskyasm2_orbital_G117:
.long 0x3e189375
.Lskyasm2_orbital_G118:
.long 0x3fde9bd4
.Lskyasm2_orbital_G119:
.long 0x3f6147ae
.Lskyasm2_orbital_G120:
.long 0x3e3d70a4
.Lskyasm2_orbital_G121:
.long 0x3e828f5c
.Lskyasm2_orbital_G122:
.long 0x3eb4bc6a
.Lskyasm2_orbital_G123:
.long 0x3f07ae14
.Lskyasm2_orbital_G124:
.long 0x4011745c
.Lskyasm2_orbital_G125:
.long 0x3f35c28f
.Lskyasm2_orbital_G126:
.long 0x3d27ef9e
.Lskyasm2_orbital_G127:
.long 0x3cdd2f1b
.Lskyasm2_orbital_G128:
.long 0x3cac0831
.Lskyasm2_orbital_G129:
.long 0x3f870a3d
.Lskyasm2_orbital_G130:
.long 0xc0b2c560
.Lskyasm2_orbital_G131:
.long 0x3f8e147b
.Lskyasm2_orbital_G132:
.long 0x41166666
.Lskyasm2_orbital_G133:
.long 0x3f204189
.Lskyasm2_orbital_G134:
.long 0x40a5c28f
.Lskyasm2_orbital_G135:
.long 0x3f3ae148
.Lskyasm2_orbital_G136:
.long 0x3ee24dd3
.Lskyasm2_orbital_G137:
.long 0xc07906f9
.Lskyasm2_orbital_G138:
.long 0x420c0000
.Lskyasm2_orbital_G139:
.long 0x402ccccd
.Lskyasm2_orbital_G140:
.long 0x3c343958
.Lskyasm2_orbital_G141:
.long 0x3e2e147b
.Lskyasm2_orbital_G142:
.long 0x3d03126f
.Lskyasm2_orbital_G143:
.long 0x3d6d9168
.Lskyasm2_orbital_G144:
.long 0x3dc28f5c
.Lskyasm2_orbital_G145:
.long 0x3c8b4396
.Lskyasm2_orbital_G146:
.long 0x3c1374bc
.Lskyasm2_orbital_G147:
.long 0x3c03126f
.Lskyasm2_orbital_G148:
.long 0x3f59999a
.Lskyasm2_orbital_G149:
.long 0x3e428f5c
.Lskyasm2_orbital_G150:
.long 0x3f8df3b6
.Lskyasm2_orbital_G151:
.long 0x3f84dd2f
.Lskyasm2_orbital_G152:
.long 0x3f7126e9
.Lskyasm2_orbital_G153:
.long 0x3f08b439
.Lskyasm2_orbital_G154:
.long 0x3d978d50
.Lskyasm2_orbital_G155:
.long 0x3f9872b0
.Lskyasm2_orbital_G156:
.long 0x3f133333
.Lskyasm2_orbital_G157:
.long 0x3e8624dd
.Lskyasm2_orbital_G158:
.long 0x3e48b439
.Lskyasm2_orbital_G159:
.long 0x3f0c49ba
.Lskyasm2_orbital_G160:
.long 0x3e8f5c29
.Lskyasm2_orbital_G161:
.long 0x3e800000
.Lskyasm2_orbital_G162:
.long 0x3f283127
.Lskyasm2_orbital_G163:
.long 0x3ee7ef9d
.Lskyasm2_orbital_G164:
.long 0x3e408312
.Lskyasm2_orbital_G165:
.long 0x3e3f7cee
.Lskyasm2_orbital_G166:
.long 0x3db645a2
.Lskyasm2_orbital_G167:
.long 0x3db22d0e
.Lskyasm2_orbital_G168:
.long 0x3f570a3d
.Lskyasm2_orbital_G169:
.long 0x43837269
.Lskyasm2_orbital_G170:
.long 0x437c6593
.Lskyasm2_orbital_G171:
.long 0xbe158106
.Lskyasm2_orbital_G172:
.long 0x400956cd
.Lskyasm2_orbital_G173:
.long 0x3f820c4a
.Lskyasm2_orbital_G174:
.long 0x3796feb5
.Lskyasm2_orbital_G175:
.long 0x392bf76a
.Lskyasm2_orbital_G176:
.long 0x3e9eb852
.Lskyasm2_orbital_G177:
.long 0x4189eb85
.Lskyasm2_orbital_G178:
.long 0x424c0000
.Lskyasm2_orbital_G179:
.long 0x42aa0000
.Lskyasm2_orbital_G180:
.long 0x42000000
.Lskyasm2_orbital_G181:
.long 0x4029999a
.Lskyasm2_orbital_G182:
.long 0x3ef0a3d7
.Lskyasm2_orbital_G183:
.long 0x3cc49ba6
.Lskyasm2_orbital_G184:
.long 0x3c449ba6
.Lskyasm2_orbital_G185:
.long 0x3ca3d70a
.Lskyasm2_orbital_G186:
.long 0xc276e9e2
.Lskyasm2_orbital_G187:
.long 0x43090000
.Lskyasm2_orbital_G188:
.long 0x3ba0902e
.Lskyasm2_orbital_G189:
.long 0xc363ca5a
.Lskyasm2_orbital_G190:
.long 0x3bbac711
.Lskyasm2_orbital_G191:
.long 0x4033d70a
.Lskyasm2_orbital_G192:
.long 0x40f7020c
.Lskyasm2_orbital_G193:
.long 0x3b0ede55
.Lskyasm2_orbital_G194:
.long 0x3a92ccf7
.Lskyasm2_orbital_G195:
.long 0x3af9096c
.Lskyasm2_orbital_G196:
.long 0x3b7f9724
.Lskyasm2_orbital_G197:
.long 0xc24b0bb3
.Lskyasm2_orbital_G198:
.long 0x3e99999a
.Lskyasm2_orbital_G199:
.long 0x3f451eb8
.Lskyasm2_orbital_G200:
.long 0x3df5c28f
.Lskyasm2_orbital_G201:
.long 0xbc03126f
.Lskyasm2_orbital_G202:
.long 0xc189ee59
.Lskyasm2_orbital_G203:
.long 0x3ed70a3d
.Lskyasm2_orbital_G204:
.long 0x3efae148
.Lskyasm2_orbital_G205:
.long 0x38d1b717
.Lskyasm2_orbital_G206:
.long 0x3e23d70a
.Lskyasm2_orbital_G207:
.long 0x3b86594b
.Lskyasm2_orbital_G208:
.long 0x3b38cfc0
.Lskyasm2_orbital_G209:
.long 0x3f333333
.Lskyasm2_orbital_G210:
.long 0x3d5d2f1b
.Lskyasm2_orbital_G211:
.long 0x3e581062
.Lskyasm2_orbital_G212:
.long 0xc0c31f38
.Lskyasm2_orbital_G213:
.long 0x3f3851ec
.Lskyasm2_orbital_G214:
.long 0x3da5e354
.Lskyasm2_orbital_G215:
.long 0xc1286bca
.Lskyasm2_orbital_G216:
.long 0x409d1eb8
.Lskyasm2_orbital_G217:
.long 0x3e5b22d1
.Lskyasm2_orbital_G218:
.long 0xc1cd20d0
.Lskyasm2_orbital_G219:
.long 0x3e70a3d7
.Lskyasm2_orbital_G220:
.long 0x3d958106
.Lskyasm2_orbital_G221:
.long 0xc137e876
.Lskyasm2_orbital_G222:
.long 0xbe24dd2f
.Lskyasm2_orbital_G223:
.long 0x40147dec
.Lskyasm2_orbital_G224:
.long 0x3f428f5c
.Lskyasm2_orbital_G225:
.long 0x3ccccccd
.Lskyasm2_orbital_G226:
.long 0x3cf5c28f
.Lskyasm2_orbital_G227:
.long 0x3d79db23
.Lskyasm2_orbital_G228:
.long 0x3f5020c5
.Lskyasm2_orbital_G229:
.long 0x3f49ba5f
.Lskyasm2_orbital_G230:
.long 0x3ee66666
.Lskyasm2_orbital_G231:
.long 0x3e418937
.Lskyasm2_orbital_G232:
.long 0x3fab020c
.Lskyasm2_orbital_G233:
.long 0x3f5ced91
.Lskyasm2_orbital_G234:
.long 0x3edba5e3
.Lskyasm2_orbital_G235:
.long 0x3e000000
.Lskyasm2_orbital_G236:
.long 0x3f29374c
.Lskyasm2_orbital_G237:
.long 0xbde353f8
.Lskyasm2_orbital_G238:
.long 0xc13e79e8
.Lskyasm2_orbital_G239:
.long 0x3de56042
.Lskyasm2_orbital_G240:
.long 0xc0744658
.Lskyasm2_orbital_G241:
.long 0x3f55c28f
.Lskyasm2_orbital_G242:
.long 0x3f18d4fe
.Lskyasm2_orbital_G243:
.long 0x3ee04189
.Lskyasm2_orbital_G244:
.long 0x3e3851ec
.Lskyasm2_orbital_G245:
.long 0x3e116873
.Lskyasm2_orbital_G246:
.long 0x3f828f5c
.Lskyasm2_orbital_G247:
.long 0x3de353f8
.Lskyasm2_orbital_G248:
.long 0x3d449ba6
.Lskyasm2_orbital_G249:
.long 0x3d9374bc
.Lskyasm2_orbital_G250:
.long 0x3f4ccccd
.Lskyasm2_orbital_G251:
.long 0x3e676c8b
.Lskyasm2_orbital_G252:
.long 0x3d8b4396
.Lskyasm2_orbital_G253:
.long 0x3f0ccccd
.Lskyasm2_orbital_G254:
.long 0x3eae147b
.Lskyasm2_orbital_G255:
.long 0x3f30624e
.Lskyasm2_orbital_G256:
.long 0x3e3645a2
.Lskyasm2_orbital_G257:
.long 0xbb831260
.Lskyasm2_orbital_G258:
.long 0x3ef8d4fe
.Lskyasm2_orbital_G259:
.long 0x3d2c0831
.Lskyasm2_orbital_G260:
.long 0x3f19999a
.Lskyasm2_orbital_G261:
.long 0x436c0000
.Lskyasm2_orbital_G262:
.long 0x3d3020c5
.Lskyasm2_orbital_G263:
.long 0x3fcb851f
.Lskyasm2_orbital_G264:
.long 0x40370a3d
.Lskyasm2_orbital_G265:
.long 0x40c147ae
.Lskyasm2_orbital_G266:
.long 0x3e624dd3
.Lskyasm2_orbital_G267:
.long 0x3f051eb8
.Lskyasm2_orbital_G268:
.long 0x405eff1c
.Lskyasm2_orbital_G269:
.long 0x3ec7ae14
.Lskyasm2_orbital_G270:
.long 0xc01cdcdd
.Lskyasm2_orbital_G271:
.long 0x41055556
.Lskyasm2_orbital_G272:
.long 0xbba3d70a
.Lskyasm2_orbital_G273:
.long 0x42fa0001
.Lskyasm2_orbital_G274:
.long 0x3f84bc6a
.Lskyasm2_orbital_G275:
.long 0x3ced9168
.Lskyasm2_orbital_G276:
.long 0x3d7df3b6
.Lskyasm2_orbital_G277:
.long 0x3f170a3d
.Lskyasm2_orbital_G278:
.long 0x3f81cac1
.Lskyasm2_orbital_G279:
.long 0x3f791687
.Lskyasm2_orbital_G280:
.long 0x3f64dd2f
.Lskyasm2_orbital_G281:
.long 0x3fbced91
.Lskyasm2_orbital_G282:
.long 0x3f116873
.Lskyasm2_orbital_G283:
.long 0x3e7ae148
.Lskyasm2_orbital_G284:
.long 0x3eec8b40
.Lskyasm2_orbital_G285:
.long 0xbecf5c28
.Lskyasm2_orbital_G286:
.long 0xbf2624dd
.Lskyasm2_orbital_G287:
.long 0x3f78d4fe
.Lskyasm2_orbital_G288:
.long 0x3f69374c
.Lskyasm2_orbital_G289:
.long 0x3f56c8b4
.Lskyasm2_orbital_G290:
.long 0x3e570a3d
.Lskyasm2_orbital_G291:
.long 0x3eac0831
.Lskyasm2_orbital_G292:
.long 0x3efbe76d
.Lskyasm2_orbital_G293:
.long 0x3f2e978d
.Lskyasm2_orbital_G294:
.long 0x3f2872b0
.Lskyasm2_orbital_G295:
.long 0x3eb126e9
.Lskyasm2_orbital_G296:
.long 0x3ea7ef9d
.Lskyasm2_orbital_G297:
.long 0x3e49ba5e
.Lskyasm2_orbital_G298:
.long 0x3ee147ae
.Lskyasm2_orbital_G299:
.long 0x3e958106
.Lskyasm2_orbital_G300:
.long 0x3f147ae1
.Lskyasm2_orbital_G301:
.long 0x3faf5c29
.Lskyasm2_orbital_G302:
.long 0x3f2f9db2
.Lskyasm2_orbital_G303:
.long 0x3e374bc7
.Lskyasm2_orbital_G304:
.long 0x3cbc6a7f
.Lskyasm2_orbital_G305:
.long 0x3d178d50
.Lskyasm2_orbital_G306:
.long 0x3d99999a
.Lskyasm2_orbital_G307:
.long 0x3f4a3d71
.Lskyasm2_orbital_G308:
.long 0x3c83126f
.Lskyasm2_orbital_G309:
.long 0x3d3c6a7f
.Lskyasm2_orbital_G310:
.long 0x3f360419
.Lskyasm2_orbital_G311:
.long 0x3ee872b0
.Lskyasm2_orbital_G312:
.long 0x3e978d50
.Lskyasm2_orbital_G313:
.long 0x3f31eb86
.Lskyasm2_orbital_G314:
.long 0x3eddb22d
.Lskyasm2_orbital_G315:
.long 0x3f47ae14
.Lskyasm2_orbital_G316:
.long 0x40466666
/* Perihelion procedural Aurelia. Generated by emit_giant.py.
     * System V x86-64 AVX-512, all addresses local or relative.
     * See ABI.md for the two packed input and output layouts.
     * rdi input, rsi output, rdx packet count, rcx parameters,
     * r8 aligned frame, eax remaining march steps. */
.intel_syntax noprefix
.text
.equ .Lskyasm2_general_Gspill, 3072
.equ .Lskyasm2_general_Gframe, 3200
/* r8+   0  up.x */
/* r8+  64  up.y */
/* r8+ 128  up.z */
/* r8+ 192  flow.x */
/* r8+ 256  flow.y */
/* r8+ 320  flow.z */
/* r8+ 384  ceiling */
/* r8+ 448  crown */
/* r8+ 512  dark */
/* r8+ 576  wall */
/* r8+ 640  heat */
/* r8+ 704  tone.x */
/* r8+ 768  tone.y */
/* r8+ 832  tone.z */
/* r8+ 896  day */
/* r8+ 960  mu */
/* r8+1024  phase */
/* r8+1088  range */
/* r8+1152  end */
/* r8+1216  first */
/* r8+1280  sum.x */
/* r8+1344  sum.y */
/* r8+1408  sum.z */
/* r8+1472  remain */
/* r8+1536  opacity */
/* r8+1600  pos.x */
/* r8+1664  pos.y */
/* r8+1728  pos.z */
/* r8+1792  h */
/* r8+1856  solar */
/* r8+1920  width */
/* r8+1984  adv.x */
/* r8+2048  adv.y */
/* r8+2112  adv.z */
/* r8+2176  a */
/* r8+2240  b */
/* r8+2304  lift */
/* r8+2368  e */
/* r8+2432  w.x */
/* r8+2496  w.y */
/* r8+2560  w.z */
/* r8+2624  f */
/* r8+2688  detail */
/* r8+2752  micro */
/* r8+2816  gap */
/* r8+2880  body */
/* r8+2944  cover */
/* r8+3008  step */
.p2align 5
.Lskyasm2_general_giant_column:
    /* Aurelia::column. Latitude jets and the central vortex. */
    vmovups zmm0, [r8+0]
    vbroadcastss zmm1, DWORD PTR [rcx+12]
    vmulps zmm2, zmm0, zmm1
    vmovups zmm3, [r8+64]
    vbroadcastss zmm4, DWORD PTR [rcx+16]
    vmulps zmm5, zmm3, zmm4
    vaddps zmm5, zmm2, zmm5
    vmovups zmm2, [r8+128]
    vbroadcastss zmm6, DWORD PTR [rcx+20]
    vmulps zmm7, zmm2, zmm6
    vaddps zmm7, zmm5, zmm7
    vmulps zmm5, zmm7, DWORD PTR [rip+.Lskyasm2_general_G0]{1to16}
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_general_G1]
    vmulps zmm5, zmm5, zmm8
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_general_G2]
    vaddps zmm5, zmm5, zmm9
    vrndscaleps zmm10, zmm5, 1
    vsubps zmm10, zmm5, zmm10
    vsubps zmm10, zmm10, zmm9
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G3]
    vandps zmm11, zmm10, zmm5
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_general_G4]
    vmulps zmm11, zmm12, zmm11
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_general_G5]
    vsubps zmm11, zmm13, zmm11
    vmulps zmm11, zmm10, zmm11
    vandps zmm10, zmm11, zmm5
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_general_G6]
    vmulps zmm10, zmm14, zmm10
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G7]
    vaddps zmm10, zmm15, zmm10
    vmulps zmm10, zmm11, zmm10
    vmulps zmm11, zmm7, DWORD PTR [rip+.Lskyasm2_general_G8]{1to16}
    vmulps zmm11, zmm11, zmm8
    vaddps zmm11, zmm11, zmm9
    vrndscaleps zmm16, zmm11, 1
    vsubps zmm16, zmm11, zmm16
    vsubps zmm16, zmm16, zmm9
    vandps zmm11, zmm16, zmm5
    vmulps zmm11, zmm12, zmm11
    vsubps zmm11, zmm13, zmm11
    vmulps zmm11, zmm16, zmm11
    vandps zmm16, zmm11, zmm5
    vmulps zmm16, zmm14, zmm16
    vaddps zmm16, zmm15, zmm16
    vmulps zmm16, zmm11, zmm16
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_general_G9]
    vmulps zmm16, zmm11, zmm16
    vaddps zmm16, zmm10, zmm16
    vmulps zmm7, zmm7, DWORD PTR [rip+.Lskyasm2_general_G10]{1to16}
    vmulps zmm7, zmm7, zmm8
    vaddps zmm7, zmm7, zmm9
    vrndscaleps zmm10, zmm7, 1
    vsubps zmm10, zmm7, zmm10
    vsubps zmm10, zmm10, zmm9
    vandps zmm7, zmm10, zmm5
    vmulps zmm7, zmm12, zmm7
    vsubps zmm7, zmm13, zmm7
    vmulps zmm7, zmm10, zmm7
    vandps zmm10, zmm7, zmm5
    vmulps zmm10, zmm14, zmm10
    vaddps zmm10, zmm15, zmm10
    vmulps zmm10, zmm7, zmm10
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_general_G11]
    vmulps zmm10, zmm7, zmm10
    vaddps zmm10, zmm16, zmm10
    vmulps zmm16, zmm4, zmm2
    vmulps zmm7, zmm6, zmm3
    vsubps zmm7, zmm16, zmm7
    vmulps zmm16, zmm6, zmm0
    vmulps zmm11, zmm1, zmm2
    vsubps zmm11, zmm16, zmm11
    vmulps zmm16, zmm1, zmm3
    vmulps zmm17, zmm4, zmm0
    vsubps zmm17, zmm16, zmm17
    vmulps zmm7, zmm7, zmm10
    vmulps zmm11, zmm11, zmm10
    vmulps zmm10, zmm17, zmm10
    vbroadcastss zmm17, DWORD PTR [rcx+36]
    vmulps zmm16, zmm0, zmm17
    vbroadcastss zmm18, DWORD PTR [rcx+40]
    vmulps zmm19, zmm3, zmm18
    vaddps zmm19, zmm16, zmm19
    vbroadcastss zmm16, DWORD PTR [rcx+44]
    vmulps zmm20, zmm2, zmm16
    vaddps zmm20, zmm19, zmm20
    vmulps zmm20, zmm20, DWORD PTR [rip+.Lskyasm2_general_G12]{1to16}
    vbroadcastss zmm19, DWORD PTR [rcx+48]
    vmulps zmm21, zmm0, zmm19
    vbroadcastss zmm22, DWORD PTR [rcx+52]
    vmulps zmm23, zmm3, zmm22
    vaddps zmm23, zmm21, zmm23
    vbroadcastss zmm21, DWORD PTR [rcx+56]
    vmulps zmm24, zmm2, zmm21
    vaddps zmm24, zmm23, zmm24
    vmulps zmm24, zmm24, DWORD PTR [rip+.Lskyasm2_general_G13]{1to16}
    vmulps zmm23, zmm20, zmm20
    vmulps zmm25, zmm24, zmm24
    vaddps zmm25, zmm23, zmm25
    vmulps zmm23, zmm0, DWORD PTR [rip+.Lskyasm2_general_G14]{1to16}
    vmulps zmm26, zmm3, DWORD PTR [rip+.Lskyasm2_general_G15]{1to16}
    vaddps zmm26, zmm23, zmm26
    vmulps zmm23, zmm2, DWORD PTR [rip+.Lskyasm2_general_G16]{1to16}
    vaddps zmm23, zmm26, zmm23
    vbroadcastss zmm26, DWORD PTR [rip+.Lskyasm2_general_G17]
    vxorps zmm23, zmm23, zmm26
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_general_G18]
    vmaxps zmm23, zmm27, zmm23
    vmulps zmm23, zmm23, DWORD PTR [rip+.Lskyasm2_general_G19]{1to16}
    vaddps zmm23, zmm25, zmm23
    vmaxps zmm23, zmm23, zmm27
    vsqrtps zmm23, zmm23
    vsubps zmm25, zmm23, DWORD PTR [rip+.Lskyasm2_general_G20]{1to16}
    vmulps zmm25, zmm25, DWORD PTR [rip+.Lskyasm2_general_G21]{1to16}
    vmaxps zmm25, zmm25, zmm27
    vbroadcastss zmm28, DWORD PTR [rip+.Lskyasm2_general_G22]
    vminps zmm25, zmm25, zmm28
    vmulps zmm29, zmm25, zmm25
    vbroadcastss zmm30, DWORD PTR [rip+.Lskyasm2_general_G23]
    vmulps zmm25, zmm30, zmm25
    vbroadcastss zmm31, DWORD PTR [rip+.Lskyasm2_general_G24]
    vsubps zmm25, zmm31, zmm25
    vmulps zmm25, zmm29, zmm25
    vmulps zmm29, zmm23, zmm23
    vmulps zmm29, zmm29, DWORD PTR [rip+.Lskyasm2_general_G25]{1to16}
    vaddps zmm29, zmm28, zmm29
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_general_G26]
    vbroadcastss zmm4, DWORD PTR [rcx+60]
    vmulps zmm6, zmm6, zmm4
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_general_G27]
    vaddps zmm6, zmm1, zmm6
    vmulps zmm6, zmm6, zmm25
    vdivps zmm6, zmm6, zmm29
    vmulps zmm1, zmm6, zmm8
    vaddps zmm1, zmm1, zmm9
    vmovaps [r8+.Lskyasm2_general_Gspill+0], zmm23
    vrndscaleps zmm23, zmm1, 1
    vsubps zmm23, zmm1, zmm23
    vsubps zmm23, zmm23, zmm9
    vandps zmm1, zmm23, zmm5
    vmulps zmm1, zmm12, zmm1
    vsubps zmm1, zmm13, zmm1
    vmulps zmm1, zmm23, zmm1
    vandps zmm23, zmm1, zmm5
    vmulps zmm23, zmm14, zmm23
    vaddps zmm23, zmm15, zmm23
    vmulps zmm23, zmm1, zmm23
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_general_G28]
    vaddps zmm6, zmm6, zmm1
    vmulps zmm6, zmm6, zmm8
    vaddps zmm6, zmm6, zmm9
    vrndscaleps zmm31, zmm6, 1
    vsubps zmm31, zmm6, zmm31
    vsubps zmm31, zmm31, zmm9
    vandps zmm6, zmm31, zmm5
    vmulps zmm6, zmm12, zmm6
    vsubps zmm6, zmm13, zmm6
    vmulps zmm6, zmm31, zmm6
    vandps zmm31, zmm6, zmm5
    vmulps zmm31, zmm14, zmm31
    vaddps zmm31, zmm15, zmm31
    vmulps zmm31, zmm6, zmm31
    vxorps zmm26, zmm24, zmm26
    vmulps zmm26, zmm26, DWORD PTR [rip+.Lskyasm2_general_G29]{1to16}
    vmulps zmm6, zmm17, zmm26
    vmulps zmm30, zmm18, zmm26
    vmulps zmm26, zmm16, zmm26
    vmulps zmm1, zmm20, DWORD PTR [rip+.Lskyasm2_general_G30]{1to16}
    vmulps zmm15, zmm19, zmm1
    vmulps zmm14, zmm22, zmm1
    vmulps zmm1, zmm21, zmm1
    vaddps zmm15, zmm6, zmm15
    vaddps zmm14, zmm30, zmm14
    vaddps zmm1, zmm26, zmm1
    vbroadcastss zmm26, DWORD PTR [rip+.Lskyasm2_general_G31]
    vdivps zmm29, zmm26, zmm29
    vmulps zmm15, zmm15, zmm29
    vmulps zmm14, zmm14, zmm29
    vmulps zmm29, zmm1, zmm29
    vsubps zmm15, zmm15, zmm7
    vsubps zmm14, zmm14, zmm11
    vsubps zmm29, zmm29, zmm10
    vmulps zmm15, zmm15, zmm25
    vmulps zmm14, zmm14, zmm25
    vmulps zmm29, zmm29, zmm25
    vaddps zmm15, zmm7, zmm15
    vaddps zmm14, zmm11, zmm14
    vaddps zmm29, zmm10, zmm29
    vmovaps [r8+192], zmm15
    vmovaps [r8+256], zmm14
    vmovaps [r8+320], zmm29
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G32]
    vmulps zmm4, zmm10, zmm4
    vmulps zmm4, zmm4, DWORD PTR [rip+.Lskyasm2_general_G33]{1to16}
    vmulps zmm15, zmm15, zmm4
    vmulps zmm14, zmm14, zmm4
    vmulps zmm4, zmm29, zmm4
    vaddps zmm15, zmm0, zmm15
    vaddps zmm14, zmm3, zmm14
    vaddps zmm4, zmm2, zmm4
    vmulps zmm2, zmm20, zmm31
    vmulps zmm3, zmm24, zmm23
    vsubps zmm3, zmm2, zmm3
    vsubps zmm3, zmm3, zmm20
    vmulps zmm3, zmm3, DWORD PTR [rip+.Lskyasm2_general_G34]{1to16}
    vmulps zmm2, zmm17, zmm3
    vmulps zmm0, zmm18, zmm3
    vmulps zmm3, zmm16, zmm3
    vaddps zmm2, zmm15, zmm2
    vaddps zmm0, zmm14, zmm0
    vaddps zmm3, zmm4, zmm3
    vmulps zmm23, zmm20, zmm23
    vmulps zmm31, zmm24, zmm31
    vaddps zmm31, zmm23, zmm31
    vsubps zmm24, zmm31, zmm24
    vmulps zmm24, zmm24, DWORD PTR [rip+.Lskyasm2_general_G35]{1to16}
    vmulps zmm31, zmm19, zmm24
    vmulps zmm23, zmm22, zmm24
    vmulps zmm24, zmm21, zmm24
    vaddps zmm31, zmm2, zmm31
    vaddps zmm23, zmm0, zmm23
    vaddps zmm24, zmm3, zmm24
    /* Backtrace the four secondary vortices. */
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_general_G36]
    vsubps zmm0, zmm31, zmm3
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_general_G37]
    vsubps zmm20, zmm23, zmm2
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_general_G38]
    vsubps zmm14, zmm24, zmm4
    vmulps zmm0, zmm0, zmm0
    vmulps zmm20, zmm20, zmm20
    vaddps zmm20, zmm0, zmm20
    vmulps zmm14, zmm14, zmm14
    vaddps zmm14, zmm20, zmm14
    vmaxps zmm14, zmm14, zmm27
    vsqrtps zmm14, zmm14
    vdivps zmm14, zmm14, DWORD PTR [rip+.Lskyasm2_general_G39]{1to16}
    vmulps zmm14, zmm14, zmm14
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_general_G40]
    vmulps zmm14, zmm20, zmm14
    vaddps zmm14, zmm28, zmm14
    vmulps zmm0, zmm14, zmm14
    vmulps zmm0, zmm0, zmm0
    vmulps zmm14, zmm0, zmm14
    vdivps zmm14, zmm28, zmm14
    vbroadcastss zmm0, DWORD PTR [rip+.Lskyasm2_general_G41]
    vmulps zmm14, zmm0, zmm14
    vmulps zmm0, zmm2, zmm24
    vmulps zmm15, zmm4, zmm23
    vsubps zmm15, zmm0, zmm15
    vmulps zmm0, zmm4, zmm31
    vmulps zmm29, zmm3, zmm24
    vsubps zmm29, zmm0, zmm29
    vmulps zmm0, zmm3, zmm23
    vmulps zmm10, zmm2, zmm31
    vsubps zmm10, zmm0, zmm10
    vmulps zmm0, zmm14, zmm8
    vaddps zmm0, zmm0, zmm9
    vrndscaleps zmm11, zmm0, 1
    vsubps zmm11, zmm0, zmm11
    vsubps zmm11, zmm11, zmm9
    vandps zmm0, zmm11, zmm5
    vmulps zmm0, zmm12, zmm0
    vsubps zmm0, zmm13, zmm0
    vmulps zmm0, zmm11, zmm0
    vandps zmm11, zmm0, zmm5
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_general_G6]
    vmulps zmm11, zmm7, zmm11
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_general_G7]
    vaddps zmm11, zmm1, zmm11
    vmulps zmm11, zmm0, zmm11
    vbroadcastss zmm0, DWORD PTR [rip+.Lskyasm2_general_G28]
    vaddps zmm14, zmm14, zmm0
    vmulps zmm14, zmm14, zmm8
    vaddps zmm14, zmm14, zmm9
    vrndscaleps zmm26, zmm14, 1
    vsubps zmm26, zmm14, zmm26
    vsubps zmm26, zmm26, zmm9
    vandps zmm14, zmm26, zmm5
    vmulps zmm14, zmm12, zmm14
    vsubps zmm14, zmm13, zmm14
    vmulps zmm14, zmm26, zmm14
    vandps zmm26, zmm14, zmm5
    vmulps zmm26, zmm7, zmm26
    vaddps zmm26, zmm1, zmm26
    vmulps zmm26, zmm14, zmm26
    vmulps zmm14, zmm15, zmm11
    vmulps zmm30, zmm29, zmm11
    vmulps zmm11, zmm10, zmm11
    vaddps zmm14, zmm31, zmm14
    vaddps zmm30, zmm23, zmm30
    vaddps zmm11, zmm24, zmm11
    vmulps zmm24, zmm2, zmm10
    vmulps zmm23, zmm4, zmm29
    vsubps zmm23, zmm24, zmm23
    vmulps zmm4, zmm4, zmm15
    vmulps zmm10, zmm3, zmm10
    vsubps zmm10, zmm4, zmm10
    vmulps zmm29, zmm3, zmm29
    vmulps zmm15, zmm2, zmm15
    vsubps zmm15, zmm29, zmm15
    vsubps zmm26, zmm28, zmm26
    vmulps zmm23, zmm23, zmm26
    vmulps zmm10, zmm10, zmm26
    vmulps zmm26, zmm15, zmm26
    vaddps zmm23, zmm14, zmm23
    vaddps zmm10, zmm30, zmm10
    vaddps zmm26, zmm11, zmm26
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_general_G42]
    vsubps zmm30, zmm23, zmm11
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_general_G43]
    vsubps zmm15, zmm10, zmm14
    vbroadcastss zmm29, DWORD PTR [rip+.Lskyasm2_general_G44]
    vsubps zmm2, zmm26, zmm29
    vmulps zmm30, zmm30, zmm30
    vmulps zmm15, zmm15, zmm15
    vaddps zmm15, zmm30, zmm15
    vmulps zmm2, zmm2, zmm2
    vaddps zmm2, zmm15, zmm2
    vmaxps zmm2, zmm2, zmm27
    vsqrtps zmm2, zmm2
    vdivps zmm2, zmm2, DWORD PTR [rip+.Lskyasm2_general_G45]{1to16}
    vmulps zmm2, zmm2, zmm2
    vmulps zmm2, zmm20, zmm2
    vaddps zmm2, zmm28, zmm2
    vmulps zmm15, zmm2, zmm2
    vmulps zmm15, zmm15, zmm15
    vmulps zmm2, zmm15, zmm2
    vdivps zmm2, zmm28, zmm2
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G46]
    vmulps zmm2, zmm15, zmm2
    vmulps zmm15, zmm14, zmm26
    vmulps zmm30, zmm29, zmm10
    vsubps zmm30, zmm15, zmm30
    vmulps zmm15, zmm29, zmm23
    vmulps zmm3, zmm11, zmm26
    vsubps zmm3, zmm15, zmm3
    vmulps zmm15, zmm11, zmm10
    vmulps zmm4, zmm14, zmm23
    vsubps zmm4, zmm15, zmm4
    vmulps zmm15, zmm2, zmm8
    vaddps zmm15, zmm15, zmm9
    vrndscaleps zmm24, zmm15, 1
    vsubps zmm24, zmm15, zmm24
    vsubps zmm24, zmm24, zmm9
    vandps zmm15, zmm24, zmm5
    vmulps zmm15, zmm12, zmm15
    vsubps zmm15, zmm13, zmm15
    vmulps zmm15, zmm24, zmm15
    vandps zmm24, zmm15, zmm5
    vmulps zmm24, zmm7, zmm24
    vaddps zmm24, zmm1, zmm24
    vmulps zmm24, zmm15, zmm24
    vaddps zmm2, zmm2, zmm0
    vmulps zmm2, zmm2, zmm8
    vaddps zmm2, zmm2, zmm9
    vrndscaleps zmm15, zmm2, 1
    vsubps zmm15, zmm2, zmm15
    vsubps zmm15, zmm15, zmm9
    vandps zmm2, zmm15, zmm5
    vmulps zmm2, zmm12, zmm2
    vsubps zmm2, zmm13, zmm2
    vmulps zmm2, zmm15, zmm2
    vandps zmm15, zmm2, zmm5
    vmulps zmm15, zmm7, zmm15
    vaddps zmm15, zmm1, zmm15
    vmulps zmm15, zmm2, zmm15
    vmulps zmm2, zmm30, zmm24
    vmulps zmm31, zmm3, zmm24
    vmulps zmm24, zmm4, zmm24
    vaddps zmm2, zmm23, zmm2
    vaddps zmm31, zmm10, zmm31
    vaddps zmm24, zmm26, zmm24
    vmulps zmm26, zmm14, zmm4
    vmulps zmm10, zmm29, zmm3
    vsubps zmm10, zmm26, zmm10
    vmulps zmm29, zmm29, zmm30
    vmulps zmm4, zmm11, zmm4
    vsubps zmm4, zmm29, zmm4
    vmulps zmm3, zmm11, zmm3
    vmulps zmm30, zmm14, zmm30
    vsubps zmm30, zmm3, zmm30
    vsubps zmm15, zmm28, zmm15
    vmulps zmm10, zmm10, zmm15
    vmulps zmm4, zmm4, zmm15
    vmulps zmm15, zmm30, zmm15
    vaddps zmm10, zmm2, zmm10
    vaddps zmm4, zmm31, zmm4
    vaddps zmm15, zmm24, zmm15
    vbroadcastss zmm24, DWORD PTR [rip+.Lskyasm2_general_G47]
    vsubps zmm31, zmm10, zmm24
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_general_G48]
    vsubps zmm30, zmm4, zmm2
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_general_G49]
    vsubps zmm14, zmm15, zmm3
    vmulps zmm31, zmm31, zmm31
    vmulps zmm30, zmm30, zmm30
    vaddps zmm30, zmm31, zmm30
    vmulps zmm14, zmm14, zmm14
    vaddps zmm14, zmm30, zmm14
    vmaxps zmm14, zmm14, zmm27
    vsqrtps zmm14, zmm14
    vdivps zmm14, zmm14, DWORD PTR [rip+.Lskyasm2_general_G50]{1to16}
    vmulps zmm14, zmm14, zmm14
    vmulps zmm14, zmm20, zmm14
    vaddps zmm14, zmm28, zmm14
    vmulps zmm30, zmm14, zmm14
    vmulps zmm30, zmm30, zmm30
    vmulps zmm14, zmm30, zmm14
    vdivps zmm14, zmm28, zmm14
    vbroadcastss zmm30, DWORD PTR [rip+.Lskyasm2_general_G51]
    vmulps zmm14, zmm30, zmm14
    vmulps zmm30, zmm2, zmm15
    vmulps zmm31, zmm3, zmm4
    vsubps zmm31, zmm30, zmm31
    vmulps zmm30, zmm3, zmm10
    vmulps zmm11, zmm24, zmm15
    vsubps zmm11, zmm30, zmm11
    vmulps zmm30, zmm24, zmm4
    vmulps zmm29, zmm2, zmm10
    vsubps zmm29, zmm30, zmm29
    vmulps zmm30, zmm14, zmm8
    vaddps zmm30, zmm30, zmm9
    vrndscaleps zmm26, zmm30, 1
    vsubps zmm26, zmm30, zmm26
    vsubps zmm26, zmm26, zmm9
    vandps zmm30, zmm26, zmm5
    vmulps zmm30, zmm12, zmm30
    vsubps zmm30, zmm13, zmm30
    vmulps zmm30, zmm26, zmm30
    vandps zmm26, zmm30, zmm5
    vmulps zmm26, zmm7, zmm26
    vaddps zmm26, zmm1, zmm26
    vmulps zmm26, zmm30, zmm26
    vaddps zmm14, zmm14, zmm0
    vmulps zmm14, zmm14, zmm8
    vaddps zmm14, zmm14, zmm9
    vrndscaleps zmm30, zmm14, 1
    vsubps zmm30, zmm14, zmm30
    vsubps zmm30, zmm30, zmm9
    vandps zmm14, zmm30, zmm5
    vmulps zmm14, zmm12, zmm14
    vsubps zmm14, zmm13, zmm14
    vmulps zmm14, zmm30, zmm14
    vandps zmm30, zmm14, zmm5
    vmulps zmm30, zmm7, zmm30
    vaddps zmm30, zmm1, zmm30
    vmulps zmm30, zmm14, zmm30
    vmulps zmm14, zmm31, zmm26
    vmulps zmm23, zmm11, zmm26
    vmulps zmm26, zmm29, zmm26
    vaddps zmm14, zmm10, zmm14
    vaddps zmm23, zmm4, zmm23
    vaddps zmm26, zmm15, zmm26
    vmulps zmm15, zmm2, zmm29
    vmulps zmm4, zmm3, zmm11
    vsubps zmm4, zmm15, zmm4
    vmulps zmm3, zmm3, zmm31
    vmulps zmm29, zmm24, zmm29
    vsubps zmm29, zmm3, zmm29
    vmulps zmm11, zmm24, zmm11
    vmulps zmm31, zmm2, zmm31
    vsubps zmm31, zmm11, zmm31
    vsubps zmm30, zmm28, zmm30
    vmulps zmm4, zmm4, zmm30
    vmulps zmm29, zmm29, zmm30
    vmulps zmm30, zmm31, zmm30
    vaddps zmm4, zmm14, zmm4
    vaddps zmm29, zmm23, zmm29
    vaddps zmm30, zmm26, zmm30
    vbroadcastss zmm26, DWORD PTR [rip+.Lskyasm2_general_G52]
    vsubps zmm23, zmm4, zmm26
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_general_G53]
    vsubps zmm31, zmm29, zmm14
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_general_G54]
    vsubps zmm2, zmm30, zmm11
    vmulps zmm23, zmm23, zmm23
    vmulps zmm31, zmm31, zmm31
    vaddps zmm31, zmm23, zmm31
    vmulps zmm2, zmm2, zmm2
    vaddps zmm2, zmm31, zmm2
    vmaxps zmm2, zmm2, zmm27
    vsqrtps zmm2, zmm2
    vdivps zmm2, zmm2, DWORD PTR [rip+.Lskyasm2_general_G55]{1to16}
    vmulps zmm2, zmm2, zmm2
    vmulps zmm2, zmm20, zmm2
    vaddps zmm2, zmm28, zmm2
    vmulps zmm31, zmm2, zmm2
    vmulps zmm31, zmm31, zmm31
    vmulps zmm2, zmm31, zmm2
    vdivps zmm2, zmm28, zmm2
    vbroadcastss zmm31, DWORD PTR [rip+.Lskyasm2_general_G56]
    vmulps zmm2, zmm31, zmm2
    vmulps zmm31, zmm14, zmm30
    vmulps zmm23, zmm11, zmm29
    vsubps zmm23, zmm31, zmm23
    vmulps zmm31, zmm11, zmm4
    vmulps zmm24, zmm26, zmm30
    vsubps zmm24, zmm31, zmm24
    vmulps zmm31, zmm26, zmm29
    vmulps zmm3, zmm14, zmm4
    vsubps zmm3, zmm31, zmm3
    vmulps zmm31, zmm2, zmm8
    vaddps zmm31, zmm31, zmm9
    vrndscaleps zmm15, zmm31, 1
    vsubps zmm15, zmm31, zmm15
    vsubps zmm15, zmm15, zmm9
    vandps zmm31, zmm15, zmm5
    vmulps zmm31, zmm12, zmm31
    vsubps zmm31, zmm13, zmm31
    vmulps zmm31, zmm15, zmm31
    vandps zmm15, zmm31, zmm5
    vmulps zmm15, zmm7, zmm15
    vaddps zmm15, zmm1, zmm15
    vmulps zmm15, zmm31, zmm15
    vaddps zmm0, zmm2, zmm0
    vmulps zmm0, zmm0, zmm8
    vaddps zmm0, zmm0, zmm9
    vrndscaleps zmm2, zmm0, 1
    vsubps zmm2, zmm0, zmm2
    vsubps zmm2, zmm2, zmm9
    vandps zmm0, zmm2, zmm5
    vmulps zmm0, zmm12, zmm0
    vsubps zmm0, zmm13, zmm0
    vmulps zmm0, zmm2, zmm0
    vandps zmm2, zmm0, zmm5
    vmulps zmm2, zmm7, zmm2
    vaddps zmm2, zmm1, zmm2
    vmulps zmm2, zmm0, zmm2
    vmulps zmm0, zmm23, zmm15
    vmulps zmm31, zmm24, zmm15
    vmulps zmm15, zmm3, zmm15
    vaddps zmm0, zmm4, zmm0
    vaddps zmm31, zmm29, zmm31
    vaddps zmm15, zmm30, zmm15
    vmulps zmm30, zmm14, zmm3
    vmulps zmm29, zmm11, zmm24
    vsubps zmm29, zmm30, zmm29
    vmulps zmm11, zmm11, zmm23
    vmulps zmm3, zmm26, zmm3
    vsubps zmm3, zmm11, zmm3
    vmulps zmm24, zmm26, zmm24
    vmulps zmm23, zmm14, zmm23
    vsubps zmm23, zmm24, zmm23
    vsubps zmm2, zmm28, zmm2
    vmulps zmm29, zmm29, zmm2
    vmulps zmm3, zmm3, zmm2
    vmulps zmm2, zmm23, zmm2
    vaddps zmm29, zmm0, zmm29
    vaddps zmm3, zmm31, zmm3
    vaddps zmm2, zmm15, zmm2
    /* Advected convection, billows, curl and filaments. */
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G57]
    vmulps zmm31, zmm29, zmm15
    vmulps zmm0, zmm3, zmm15
    vmulps zmm15, zmm2, zmm15
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_general_G58]
    vaddps zmm31, zmm31, zmm23
    vaddps zmm0, zmm0, DWORD PTR [rip+.Lskyasm2_general_G59]{1to16}
    vaddps zmm15, zmm15, DWORD PTR [rip+.Lskyasm2_general_G60]{1to16}
    vrndscaleps zmm24, zmm31, 1
    vrndscaleps zmm14, zmm0, 1
    vrndscaleps zmm26, zmm15, 1
    vcvttps2dq zmm11, zmm24
    vcvttps2dq zmm30, zmm14
    vcvttps2dq zmm4, zmm26
    vsubps zmm24, zmm31, zmm24
    vmulps zmm31, zmm24, zmm24
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G23]
    vmulps zmm24, zmm10, zmm24
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_general_G24]
    vsubps zmm24, zmm6, zmm24
    vmulps zmm24, zmm31, zmm24
    vsubps zmm14, zmm0, zmm14
    vmulps zmm0, zmm14, zmm14
    vmulps zmm14, zmm10, zmm14
    vsubps zmm14, zmm6, zmm14
    vmulps zmm14, zmm0, zmm14
    vsubps zmm26, zmm15, zmm26
    vmulps zmm15, zmm26, zmm26
    vmulps zmm26, zmm10, zmm26
    vsubps zmm26, zmm6, zmm26
    vmulps zmm26, zmm15, zmm26
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G61]
    vpmulld zmm11, zmm11, zmm15
    vbroadcastss zmm0, DWORD PTR [rip+.Lskyasm2_general_G62]
    vpmulld zmm30, zmm30, zmm0
    vbroadcastss zmm31, DWORD PTR [rip+.Lskyasm2_general_G63]
    vpmulld zmm4, zmm4, zmm31
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_general_G64]
    vpaddd zmm11, zmm11, zmm20
    vpaddd zmm4, zmm30, zmm4
    vpaddd zmm4, zmm11, zmm4
    vpaddd zmm11, zmm4, zmm15
    vpaddd zmm30, zmm4, zmm0
    vbroadcastss zmm28, DWORD PTR [rip+.Lskyasm2_general_G65]
    vpaddd zmm27, zmm4, zmm28
    vpsrld zmm1, zmm4, 15
    vpsrld zmm7, zmm11, 15
    vpsrld zmm13, zmm30, 15
    vpsrld zmm12, zmm27, 15
    vpxord zmm1, zmm4, zmm1
    vpxord zmm7, zmm11, zmm7
    vpxord zmm13, zmm30, zmm13
    vpxord zmm12, zmm27, zmm12
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_general_G66]
    vpmulld zmm1, zmm1, zmm27
    vpmulld zmm7, zmm7, zmm27
    vpmulld zmm13, zmm13, zmm27
    vpmulld zmm12, zmm12, zmm27
    vcvtdq2ps zmm1, zmm1
    vcvtdq2ps zmm7, zmm7
    vcvtdq2ps zmm13, zmm13
    vcvtdq2ps zmm12, zmm12
    vsubps zmm7, zmm7, zmm1
    vmulps zmm7, zmm7, zmm24
    vaddps zmm7, zmm1, zmm7
    vsubps zmm12, zmm12, zmm13
    vmulps zmm12, zmm12, zmm24
    vaddps zmm12, zmm13, zmm12
    vsubps zmm12, zmm12, zmm7
    vmulps zmm12, zmm12, zmm14
    vaddps zmm12, zmm7, zmm12
    vpaddd zmm7, zmm4, zmm31
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_general_G67]
    vpaddd zmm1, zmm4, zmm13
    vbroadcastss zmm30, DWORD PTR [rip+.Lskyasm2_general_G68]
    vpaddd zmm11, zmm4, zmm30
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G69]
    vpaddd zmm4, zmm4, zmm5
    vpsrld zmm9, zmm7, 15
    vpsrld zmm8, zmm1, 15
    vmovaps [r8+.Lskyasm2_general_Gspill+64], zmm25
    vpsrld zmm25, zmm11, 15
    vpsrld zmm5, zmm4, 15
    vpxord zmm9, zmm7, zmm9
    vpxord zmm8, zmm1, zmm8
    vpxord zmm25, zmm11, zmm25
    vpxord zmm5, zmm4, zmm5
    vpmulld zmm9, zmm9, zmm27
    vpmulld zmm8, zmm8, zmm27
    vpmulld zmm25, zmm25, zmm27
    vpmulld zmm5, zmm5, zmm27
    vcvtdq2ps zmm9, zmm9
    vcvtdq2ps zmm8, zmm8
    vcvtdq2ps zmm25, zmm25
    vcvtdq2ps zmm5, zmm5
    vsubps zmm8, zmm8, zmm9
    vmulps zmm8, zmm8, zmm24
    vaddps zmm8, zmm9, zmm8
    vsubps zmm5, zmm5, zmm25
    vmulps zmm24, zmm5, zmm24
    vaddps zmm24, zmm25, zmm24
    vsubps zmm24, zmm24, zmm8
    vmulps zmm14, zmm24, zmm14
    vaddps zmm14, zmm8, zmm14
    vsubps zmm14, zmm14, zmm12
    vmulps zmm26, zmm14, zmm26
    vaddps zmm26, zmm12, zmm26
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_general_G70]
    vmulps zmm26, zmm26, zmm12
    vmulps zmm14, zmm29, DWORD PTR [rcx+12]{1to16}
    vmulps zmm8, zmm3, DWORD PTR [rcx+16]{1to16}
    vaddps zmm8, zmm14, zmm8
    vmulps zmm14, zmm2, DWORD PTR [rcx+20]{1to16}
    vaddps zmm14, zmm8, zmm14
    vmulps zmm17, zmm29, zmm17
    vmulps zmm18, zmm3, zmm18
    vaddps zmm18, zmm17, zmm18
    vmulps zmm16, zmm2, zmm16
    vaddps zmm16, zmm18, zmm16
    vmulps zmm19, zmm29, zmm19
    vmulps zmm22, zmm3, zmm22
    vaddps zmm22, zmm19, zmm22
    vmulps zmm21, zmm2, zmm21
    vaddps zmm21, zmm22, zmm21
    vmulps zmm21, zmm21, DWORD PTR [rip+.Lskyasm2_general_G71]{1to16}
    vmulps zmm22, zmm2, DWORD PTR [rip+.Lskyasm2_general_G72]{1to16}
    vaddps zmm22, zmm21, zmm22
    vmulps zmm16, zmm16, zmm23
    vmulps zmm23, zmm22, zmm23
    vmulps zmm22, zmm14, DWORD PTR [rip+.Lskyasm2_general_G73]{1to16}
    vmulps zmm21, zmm26, DWORD PTR [rip+.Lskyasm2_general_G74]{1to16}
    vmulps zmm19, zmm26, DWORD PTR [rip+.Lskyasm2_general_G75]{1to16}
    vmulps zmm18, zmm26, DWORD PTR [rip+.Lskyasm2_general_G76]{1to16}
    vaddps zmm21, zmm16, zmm21
    vaddps zmm19, zmm23, zmm19
    vaddps zmm18, zmm22, zmm18
    vrndscaleps zmm22, zmm21, 1
    vrndscaleps zmm23, zmm19, 1
    vrndscaleps zmm16, zmm18, 1
    vcvttps2dq zmm17, zmm22
    vcvttps2dq zmm8, zmm23
    vcvttps2dq zmm24, zmm16
    vsubps zmm22, zmm21, zmm22
    vmulps zmm25, zmm22, zmm22
    vmulps zmm22, zmm10, zmm22
    vsubps zmm22, zmm6, zmm22
    vmulps zmm22, zmm25, zmm22
    vsubps zmm23, zmm19, zmm23
    vmulps zmm25, zmm23, zmm23
    vmulps zmm23, zmm10, zmm23
    vsubps zmm23, zmm6, zmm23
    vmulps zmm23, zmm25, zmm23
    vsubps zmm16, zmm18, zmm16
    vmulps zmm25, zmm16, zmm16
    vmulps zmm16, zmm10, zmm16
    vsubps zmm16, zmm6, zmm16
    vmulps zmm16, zmm25, zmm16
    vpmulld zmm17, zmm17, zmm15
    vpmulld zmm8, zmm8, zmm0
    vpmulld zmm24, zmm24, zmm31
    vpaddd zmm17, zmm17, zmm20
    vpaddd zmm24, zmm8, zmm24
    vpaddd zmm24, zmm17, zmm24
    vpaddd zmm17, zmm24, zmm15
    vpaddd zmm8, zmm24, zmm0
    vpaddd zmm25, zmm24, zmm28
    vpsrld zmm5, zmm24, 15
    vpsrld zmm9, zmm17, 15
    vpsrld zmm4, zmm8, 15
    vpsrld zmm11, zmm25, 15
    vpxord zmm5, zmm24, zmm5
    vpxord zmm9, zmm17, zmm9
    vpxord zmm4, zmm8, zmm4
    vpxord zmm11, zmm25, zmm11
    vpmulld zmm5, zmm5, zmm27
    vpmulld zmm9, zmm9, zmm27
    vpmulld zmm4, zmm4, zmm27
    vpmulld zmm11, zmm11, zmm27
    vcvtdq2ps zmm5, zmm5
    vcvtdq2ps zmm9, zmm9
    vcvtdq2ps zmm4, zmm4
    vcvtdq2ps zmm11, zmm11
    vsubps zmm9, zmm9, zmm5
    vmulps zmm9, zmm9, zmm22
    vaddps zmm9, zmm5, zmm9
    vsubps zmm11, zmm11, zmm4
    vmulps zmm11, zmm11, zmm22
    vaddps zmm11, zmm4, zmm11
    vsubps zmm11, zmm11, zmm9
    vmulps zmm11, zmm11, zmm23
    vaddps zmm11, zmm9, zmm11
    vpaddd zmm9, zmm24, zmm31
    vpaddd zmm4, zmm24, zmm13
    vpaddd zmm5, zmm24, zmm30
    vbroadcastss zmm25, DWORD PTR [rip+.Lskyasm2_general_G69]
    vpaddd zmm24, zmm24, zmm25
    vpsrld zmm8, zmm9, 15
    vpsrld zmm17, zmm4, 15
    vpsrld zmm1, zmm5, 15
    vpsrld zmm7, zmm24, 15
    vpxord zmm8, zmm9, zmm8
    vpxord zmm17, zmm4, zmm17
    vpxord zmm1, zmm5, zmm1
    vpxord zmm7, zmm24, zmm7
    vpmulld zmm8, zmm8, zmm27
    vpmulld zmm17, zmm17, zmm27
    vpmulld zmm1, zmm1, zmm27
    vpmulld zmm7, zmm7, zmm27
    vcvtdq2ps zmm8, zmm8
    vcvtdq2ps zmm17, zmm17
    vcvtdq2ps zmm1, zmm1
    vcvtdq2ps zmm7, zmm7
    vsubps zmm17, zmm17, zmm8
    vmulps zmm17, zmm17, zmm22
    vaddps zmm17, zmm8, zmm17
    vsubps zmm7, zmm7, zmm1
    vmulps zmm22, zmm7, zmm22
    vaddps zmm22, zmm1, zmm22
    vsubps zmm22, zmm22, zmm17
    vmulps zmm23, zmm22, zmm23
    vaddps zmm23, zmm17, zmm23
    vsubps zmm23, zmm23, zmm11
    vmulps zmm16, zmm23, zmm16
    vaddps zmm16, zmm11, zmm16
    vmulps zmm16, zmm16, zmm12
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_general_G77]
    vmulps zmm29, zmm29, zmm11
    vmulps zmm3, zmm3, zmm11
    vmulps zmm11, zmm2, zmm11
    vmulps zmm2, zmm16, DWORD PTR [rip+.Lskyasm2_general_G78]{1to16}
    vaddps zmm2, zmm29, zmm2
    vaddps zmm3, zmm3, zmm26
    vaddps zmm11, zmm11, zmm16
    vrndscaleps zmm29, zmm2, 1
    vrndscaleps zmm23, zmm3, 1
    vrndscaleps zmm17, zmm11, 1
    vcvttps2dq zmm22, zmm29
    vcvttps2dq zmm1, zmm23
    vcvttps2dq zmm7, zmm17
    vsubps zmm29, zmm2, zmm29
    vmulps zmm2, zmm29, zmm29
    vmulps zmm29, zmm10, zmm29
    vsubps zmm29, zmm6, zmm29
    vmulps zmm29, zmm2, zmm29
    vsubps zmm23, zmm3, zmm23
    vmulps zmm3, zmm23, zmm23
    vmulps zmm23, zmm10, zmm23
    vsubps zmm23, zmm6, zmm23
    vmulps zmm23, zmm3, zmm23
    vsubps zmm17, zmm11, zmm17
    vmulps zmm11, zmm17, zmm17
    vmulps zmm17, zmm10, zmm17
    vsubps zmm17, zmm6, zmm17
    vmulps zmm17, zmm11, zmm17
    vpmulld zmm22, zmm22, zmm15
    vpmulld zmm1, zmm1, zmm0
    vpmulld zmm7, zmm7, zmm31
    vpaddd zmm22, zmm22, zmm20
    vpaddd zmm7, zmm1, zmm7
    vpaddd zmm7, zmm22, zmm7
    vpaddd zmm22, zmm7, zmm15
    vpaddd zmm1, zmm7, zmm0
    vpaddd zmm11, zmm7, zmm28
    vpsrld zmm3, zmm7, 15
    vpsrld zmm2, zmm22, 15
    vpsrld zmm8, zmm1, 15
    vpsrld zmm24, zmm11, 15
    vpxord zmm3, zmm7, zmm3
    vpxord zmm2, zmm22, zmm2
    vpxord zmm8, zmm1, zmm8
    vpxord zmm24, zmm11, zmm24
    vpmulld zmm3, zmm3, zmm27
    vpmulld zmm2, zmm2, zmm27
    vpmulld zmm8, zmm8, zmm27
    vpmulld zmm24, zmm24, zmm27
    vcvtdq2ps zmm3, zmm3
    vcvtdq2ps zmm2, zmm2
    vcvtdq2ps zmm8, zmm8
    vcvtdq2ps zmm24, zmm24
    vsubps zmm2, zmm2, zmm3
    vmulps zmm2, zmm2, zmm29
    vaddps zmm2, zmm3, zmm2
    vsubps zmm24, zmm24, zmm8
    vmulps zmm24, zmm24, zmm29
    vaddps zmm24, zmm8, zmm24
    vsubps zmm24, zmm24, zmm2
    vmulps zmm24, zmm24, zmm23
    vaddps zmm24, zmm2, zmm24
    vpaddd zmm2, zmm7, zmm31
    vpaddd zmm8, zmm7, zmm13
    vpaddd zmm3, zmm7, zmm30
    vpaddd zmm7, zmm7, zmm25
    vpsrld zmm11, zmm2, 15
    vpsrld zmm1, zmm8, 15
    vpsrld zmm22, zmm3, 15
    vpsrld zmm5, zmm7, 15
    vpxord zmm11, zmm2, zmm11
    vpxord zmm1, zmm8, zmm1
    vpxord zmm22, zmm3, zmm22
    vpxord zmm5, zmm7, zmm5
    vpmulld zmm11, zmm11, zmm27
    vpmulld zmm1, zmm1, zmm27
    vpmulld zmm22, zmm22, zmm27
    vpmulld zmm5, zmm5, zmm27
    vcvtdq2ps zmm11, zmm11
    vcvtdq2ps zmm1, zmm1
    vcvtdq2ps zmm22, zmm22
    vcvtdq2ps zmm5, zmm5
    vsubps zmm1, zmm1, zmm11
    vmulps zmm1, zmm1, zmm29
    vaddps zmm1, zmm11, zmm1
    vsubps zmm5, zmm5, zmm22
    vmulps zmm29, zmm5, zmm29
    vaddps zmm29, zmm22, zmm29
    vsubps zmm29, zmm29, zmm1
    vmulps zmm23, zmm29, zmm23
    vaddps zmm23, zmm1, zmm23
    vsubps zmm23, zmm23, zmm24
    vmulps zmm17, zmm23, zmm17
    vaddps zmm17, zmm24, zmm17
    vmulps zmm17, zmm17, zmm12
    vbroadcastss zmm24, DWORD PTR [rip+.Lskyasm2_general_G79]
    vmulps zmm21, zmm21, zmm24
    vmulps zmm19, zmm19, zmm24
    vmulps zmm24, zmm18, zmm24
    vbroadcastss zmm18, DWORD PTR [rip+.Lskyasm2_general_G80]
    vmulps zmm18, zmm18, zmm16
    vmulps zmm23, zmm17, DWORD PTR [rip+.Lskyasm2_general_G81]{1to16}
    vaddps zmm21, zmm21, zmm17
    vaddps zmm18, zmm19, zmm18
    vaddps zmm23, zmm24, zmm23
    vrndscaleps zmm24, zmm21, 1
    vrndscaleps zmm19, zmm18, 1
    vrndscaleps zmm1, zmm23, 1
    vcvttps2dq zmm29, zmm24
    vcvttps2dq zmm22, zmm19
    vcvttps2dq zmm5, zmm1
    vsubps zmm24, zmm21, zmm24
    vmulps zmm21, zmm24, zmm24
    vmulps zmm24, zmm10, zmm24
    vsubps zmm24, zmm6, zmm24
    vmulps zmm24, zmm21, zmm24
    vsubps zmm19, zmm18, zmm19
    vmulps zmm18, zmm19, zmm19
    vmulps zmm19, zmm10, zmm19
    vsubps zmm19, zmm6, zmm19
    vmulps zmm19, zmm18, zmm19
    vsubps zmm1, zmm23, zmm1
    vmulps zmm23, zmm1, zmm1
    vmulps zmm1, zmm10, zmm1
    vsubps zmm1, zmm6, zmm1
    vmulps zmm1, zmm23, zmm1
    vpmulld zmm29, zmm29, zmm15
    vpmulld zmm22, zmm22, zmm0
    vpmulld zmm5, zmm5, zmm31
    vpaddd zmm20, zmm29, zmm20
    vpaddd zmm5, zmm22, zmm5
    vpaddd zmm5, zmm20, zmm5
    vpaddd zmm15, zmm5, zmm15
    vpaddd zmm0, zmm5, zmm0
    vpaddd zmm28, zmm5, zmm28
    vpsrld zmm20, zmm5, 15
    vpsrld zmm22, zmm15, 15
    vpsrld zmm29, zmm0, 15
    vpsrld zmm23, zmm28, 15
    vpxord zmm20, zmm5, zmm20
    vpxord zmm22, zmm15, zmm22
    vpxord zmm29, zmm0, zmm29
    vpxord zmm23, zmm28, zmm23
    vpmulld zmm20, zmm20, zmm27
    vpmulld zmm22, zmm22, zmm27
    vpmulld zmm29, zmm29, zmm27
    vpmulld zmm23, zmm23, zmm27
    vcvtdq2ps zmm20, zmm20
    vcvtdq2ps zmm22, zmm22
    vcvtdq2ps zmm29, zmm29
    vcvtdq2ps zmm23, zmm23
    vsubps zmm22, zmm22, zmm20
    vmulps zmm22, zmm22, zmm24
    vaddps zmm22, zmm20, zmm22
    vsubps zmm23, zmm23, zmm29
    vmulps zmm23, zmm23, zmm24
    vaddps zmm23, zmm29, zmm23
    vsubps zmm23, zmm23, zmm22
    vmulps zmm23, zmm23, zmm19
    vaddps zmm23, zmm22, zmm23
    vpaddd zmm31, zmm5, zmm31
    vpaddd zmm13, zmm5, zmm13
    vpaddd zmm30, zmm5, zmm30
    vpaddd zmm25, zmm5, zmm25
    vpsrld zmm5, zmm31, 15
    vpsrld zmm22, zmm13, 15
    vpsrld zmm29, zmm30, 15
    vpsrld zmm20, zmm25, 15
    vpxord zmm5, zmm31, zmm5
    vpxord zmm22, zmm13, zmm22
    vpxord zmm29, zmm30, zmm29
    vpxord zmm20, zmm25, zmm20
    vpmulld zmm5, zmm5, zmm27
    vpmulld zmm22, zmm22, zmm27
    vpmulld zmm29, zmm29, zmm27
    vpmulld zmm27, zmm20, zmm27
    vcvtdq2ps zmm5, zmm5
    vcvtdq2ps zmm22, zmm22
    vcvtdq2ps zmm29, zmm29
    vcvtdq2ps zmm27, zmm27
    vsubps zmm22, zmm22, zmm5
    vmulps zmm22, zmm22, zmm24
    vaddps zmm22, zmm5, zmm22
    vsubps zmm27, zmm27, zmm29
    vmulps zmm24, zmm27, zmm24
    vaddps zmm24, zmm29, zmm24
    vsubps zmm24, zmm24, zmm22
    vmulps zmm19, zmm24, zmm19
    vaddps zmm19, zmm22, zmm19
    vsubps zmm19, zmm19, zmm23
    vmulps zmm1, zmm19, zmm1
    vaddps zmm1, zmm23, zmm1
    vmulps zmm12, zmm1, zmm12
    /* Cloud belts and the anisotropic eye of the storm. */
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_general_G82]
    vmulps zmm26, zmm1, zmm26
    vaddps zmm26, zmm14, zmm26
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_general_G83]
    vmulps zmm14, zmm14, zmm16
    vaddps zmm14, zmm26, zmm14
    vbroadcastss zmm26, DWORD PTR [rip+.Lskyasm2_general_G84]
    vmulps zmm26, zmm26, zmm17
    vaddps zmm26, zmm14, zmm26
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_general_G85]
    vmulps zmm14, zmm14, zmm12
    vaddps zmm14, zmm26, zmm14
    vbroadcastss zmm26, DWORD PTR [rip+.Lskyasm2_general_G86]
    vmulps zmm26, zmm26, zmm14
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_general_G1]
    vmulps zmm26, zmm26, zmm1
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_general_G2]
    vaddps zmm26, zmm26, zmm23
    vrndscaleps zmm19, zmm26, 1
    vsubps zmm19, zmm26, zmm19
    vsubps zmm19, zmm19, zmm23
    vbroadcastss zmm26, DWORD PTR [rip+.Lskyasm2_general_G3]
    vandps zmm22, zmm19, zmm26
    vbroadcastss zmm24, DWORD PTR [rip+.Lskyasm2_general_G4]
    vmulps zmm22, zmm24, zmm22
    vbroadcastss zmm29, DWORD PTR [rip+.Lskyasm2_general_G5]
    vsubps zmm22, zmm29, zmm22
    vmulps zmm22, zmm19, zmm22
    vandps zmm19, zmm22, zmm26
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_general_G6]
    vmulps zmm19, zmm27, zmm19
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G7]
    vaddps zmm19, zmm5, zmm19
    vmulps zmm19, zmm22, zmm19
    vbroadcastss zmm22, DWORD PTR [rip+.Lskyasm2_general_G87]
    vmulps zmm19, zmm22, zmm19
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_general_G88]
    vmulps zmm20, zmm20, zmm14
    vmulps zmm20, zmm20, zmm1
    vaddps zmm20, zmm20, zmm23
    vrndscaleps zmm25, zmm20, 1
    vsubps zmm25, zmm20, zmm25
    vsubps zmm25, zmm25, zmm23
    vandps zmm20, zmm25, zmm26
    vmulps zmm20, zmm24, zmm20
    vsubps zmm20, zmm29, zmm20
    vmulps zmm20, zmm25, zmm20
    vandps zmm25, zmm20, zmm26
    vmulps zmm25, zmm27, zmm25
    vaddps zmm25, zmm5, zmm25
    vmulps zmm25, zmm20, zmm25
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_general_G89]
    vmulps zmm25, zmm20, zmm25
    vaddps zmm25, zmm19, zmm25
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_general_G90]
    vmulps zmm19, zmm19, zmm14
    vmulps zmm19, zmm19, zmm1
    vaddps zmm19, zmm19, zmm23
    vrndscaleps zmm20, zmm19, 1
    vsubps zmm20, zmm19, zmm20
    vsubps zmm20, zmm20, zmm23
    vandps zmm19, zmm20, zmm26
    vmulps zmm19, zmm24, zmm19
    vsubps zmm19, zmm29, zmm19
    vmulps zmm19, zmm20, zmm19
    vandps zmm20, zmm19, zmm26
    vmulps zmm20, zmm27, zmm20
    vaddps zmm20, zmm5, zmm20
    vmulps zmm20, zmm19, zmm20
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_general_G91]
    vmulps zmm20, zmm19, zmm20
    vaddps zmm20, zmm25, zmm20
    vbroadcastss zmm25, DWORD PTR [rip+.Lskyasm2_general_G92]
    vmulps zmm25, zmm25, zmm14
    vmulps zmm25, zmm25, zmm1
    vaddps zmm25, zmm25, zmm23
    vrndscaleps zmm30, zmm25, 1
    vsubps zmm30, zmm25, zmm30
    vsubps zmm30, zmm30, zmm23
    vandps zmm25, zmm30, zmm26
    vmulps zmm25, zmm24, zmm25
    vsubps zmm25, zmm29, zmm25
    vmulps zmm25, zmm30, zmm25
    vandps zmm30, zmm25, zmm26
    vmulps zmm30, zmm27, zmm30
    vaddps zmm30, zmm5, zmm30
    vmulps zmm30, zmm25, zmm30
    vbroadcastss zmm25, DWORD PTR [rip+.Lskyasm2_general_G93]
    vmulps zmm30, zmm25, zmm30
    vaddps zmm30, zmm20, zmm30
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_general_G94]
    vmulps zmm20, zmm20, zmm16
    vaddps zmm20, zmm30, zmm20
    vbroadcastss zmm30, DWORD PTR [rip+.Lskyasm2_general_G95]
    vmulps zmm30, zmm30, zmm17
    vaddps zmm30, zmm20, zmm30
    vmulps zmm19, zmm19, zmm12
    vaddps zmm19, zmm30, zmm19
    vbroadcastss zmm30, DWORD PTR [rip+.Lskyasm2_general_G96]
    vmulps zmm30, zmm30, zmm16
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_general_G97]
    vmulps zmm20, zmm20, zmm17
    vaddps zmm20, zmm30, zmm20
    vbroadcastss zmm30, DWORD PTR [rip+.Lskyasm2_general_G98]
    vmulps zmm30, zmm30, zmm12
    vaddps zmm30, zmm20, zmm30
    vmovaps zmm20, [r8+.Lskyasm2_general_Gspill+64]
    vmulps zmm30, zmm20, zmm30
    vmovaps zmm25, [r8+.Lskyasm2_general_Gspill+0]
    vaddps zmm30, zmm25, zmm30
    vsubps zmm13, zmm30, DWORD PTR [rip+.Lskyasm2_general_G99]{1to16}
    vmulps zmm13, zmm13, DWORD PTR [rip+.Lskyasm2_general_G100]{1to16}
    vbroadcastss zmm31, DWORD PTR [rip+.Lskyasm2_general_G18]
    vmaxps zmm13, zmm13, zmm31
    vbroadcastss zmm28, DWORD PTR [rip+.Lskyasm2_general_G22]
    vminps zmm13, zmm13, zmm28
    vmulps zmm0, zmm13, zmm13
    vmulps zmm13, zmm10, zmm13
    vsubps zmm13, zmm6, zmm13
    vmulps zmm13, zmm0, zmm13
    vmulps zmm13, zmm20, zmm13
    vsubps zmm0, zmm30, DWORD PTR [rip+.Lskyasm2_general_G101]{1to16}
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G102]
    vmulps zmm0, zmm15, zmm0
    vmulps zmm0, zmm0, zmm0
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G40]
    vmulps zmm0, zmm15, zmm0
    vaddps zmm0, zmm28, zmm0
    vmulps zmm18, zmm0, zmm0
    vmulps zmm18, zmm18, zmm18
    vmulps zmm0, zmm18, zmm0
    vdivps zmm0, zmm28, zmm0
    vmulps zmm0, zmm0, zmm20
    vsubps zmm18, zmm30, DWORD PTR [rip+.Lskyasm2_general_G103]{1to16}
    vbroadcastss zmm21, DWORD PTR [rip+.Lskyasm2_general_G104]
    vmulps zmm18, zmm21, zmm18
    vmulps zmm18, zmm18, zmm18
    vmulps zmm18, zmm15, zmm18
    vaddps zmm18, zmm28, zmm18
    vmulps zmm15, zmm18, zmm18
    vmulps zmm15, zmm15, zmm15
    vmulps zmm18, zmm15, zmm18
    vdivps zmm18, zmm28, zmm18
    vmulps zmm18, zmm18, zmm13
    vsubps zmm25, zmm25, zmm30
    vmulps zmm25, zmm25, DWORD PTR [rip+.Lskyasm2_general_G105]{1to16}
    vaddps zmm25, zmm30, zmm25
    vsubps zmm25, zmm25, DWORD PTR [rip+.Lskyasm2_general_G106]{1to16}
    vmulps zmm25, zmm25, DWORD PTR [rip+.Lskyasm2_general_G107]{1to16}
    vmaxps zmm25, zmm25, zmm31
    vminps zmm25, zmm25, zmm28
    vmulps zmm15, zmm25, zmm25
    vmulps zmm25, zmm10, zmm25
    vsubps zmm25, zmm6, zmm25
    vmulps zmm25, zmm15, zmm25
    vmulps zmm25, zmm25, zmm13
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G108]
    vmulps zmm30, zmm15, zmm30
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G109]
    vmulps zmm15, zmm15, zmm16
    vaddps zmm15, zmm30, zmm15
    vaddps zmm15, zmm15, zmm17
    vmulps zmm1, zmm15, zmm1
    vaddps zmm1, zmm1, zmm23
    vrndscaleps zmm15, zmm1, 1
    vsubps zmm15, zmm1, zmm15
    vsubps zmm23, zmm15, zmm23
    vandps zmm15, zmm23, zmm26
    vmulps zmm15, zmm24, zmm15
    vsubps zmm15, zmm29, zmm15
    vmulps zmm15, zmm23, zmm15
    vandps zmm23, zmm15, zmm26
    vmulps zmm23, zmm27, zmm23
    vaddps zmm23, zmm5, zmm23
    vmulps zmm23, zmm15, zmm23
    vmulps zmm23, zmm20, zmm23
    vsubps zmm20, zmm19, DWORD PTR [rip+.Lskyasm2_general_G110]{1to16}
    vmulps zmm20, zmm20, DWORD PTR [rip+.Lskyasm2_general_G111]{1to16}
    vmaxps zmm20, zmm20, zmm31
    vminps zmm20, zmm20, zmm28
    vmulps zmm15, zmm20, zmm20
    vmulps zmm20, zmm10, zmm20
    vsubps zmm20, zmm6, zmm20
    vmulps zmm20, zmm15, zmm20
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G112]
    vaddps zmm15, zmm15, zmm19
    vmaxps zmm15, zmm15, zmm31
    vminps zmm15, zmm15, zmm28
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G115]
    vmulps zmm20, zmm5, zmm20
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G113]
    vaddps zmm20, zmm5, zmm20
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G116]
    vmulps zmm5, zmm5, zmm12
    vaddps zmm5, zmm20, zmm5
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_general_G117]
    vmulps zmm20, zmm20, zmm17
    vaddps zmm20, zmm5, zmm20
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G118]
    vmulps zmm5, zmm5, zmm17
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_general_G119]
    vaddps zmm5, zmm27, zmm5
    vsubps zmm5, zmm5, zmm20
    vmulps zmm5, zmm5, zmm0
    vaddps zmm5, zmm20, zmm5
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_general_G120]
    vmulps zmm20, zmm20, zmm18
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_general_G121]
    vaddps zmm20, zmm27, zmm20
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_general_G122]
    vmulps zmm27, zmm27, zmm25
    vsubps zmm27, zmm20, zmm27
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_general_G123]
    vmulps zmm20, zmm20, zmm12
    vaddps zmm20, zmm27, zmm20
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_general_G124]
    vmulps zmm27, zmm27, zmm23
    vaddps zmm27, zmm20, zmm27
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_general_G125]
    vmulps zmm17, zmm20, zmm17
    vaddps zmm17, zmm27, zmm17
    vsubps zmm17, zmm17, zmm5
    vmulps zmm17, zmm17, zmm13
    vaddps zmm17, zmm5, zmm17
    vmovaps [r8+384], zmm17
    vmovaps [r8+448], zmm15
    vmovaps [r8+512], zmm25
    vmovaps [r8+576], zmm0
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_general_G126]
    vmulps zmm18, zmm17, zmm18
    vmulps zmm22, zmm22, zmm13
    vaddps zmm22, zmm18, zmm22
    vbroadcastss zmm18, DWORD PTR [rip+.Lskyasm2_general_G127]
    vmulps zmm18, zmm18, zmm0
    vaddps zmm18, zmm22, zmm18
    vmovaps [r8+640], zmm18
    /* Cloud colours and the red vortex. */
    vbroadcastss zmm18, DWORD PTR [rip+.Lskyasm2_general_G134]
    vmulps zmm18, zmm18, zmm15
    vbroadcastss zmm22, DWORD PTR [rip+.Lskyasm2_general_G135]
    vmulps zmm22, zmm22, zmm15
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_general_G136]
    vmulps zmm15, zmm17, zmm15
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_general_G128]
    vaddps zmm18, zmm17, zmm18
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_general_G129]
    vaddps zmm22, zmm17, zmm22
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G130]
    vaddps zmm15, zmm5, zmm15
    vsubps zmm19, zmm19, DWORD PTR [rip+.Lskyasm2_general_G139]{1to16}
    vmulps zmm19, zmm19, DWORD PTR [rip+.Lskyasm2_general_G140]{1to16}
    vmaxps zmm19, zmm19, zmm31
    vminps zmm19, zmm19, zmm28
    vmulps zmm5, zmm19, zmm19
    vmulps zmm19, zmm10, zmm19
    vsubps zmm19, zmm6, zmm19
    vmulps zmm19, zmm5, zmm19
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G141]
    vmulps zmm19, zmm5, zmm19
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G137]
    vsubps zmm5, zmm5, zmm18
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_general_G138]
    vsubps zmm27, zmm27, zmm22
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_general_G131]
    vsubps zmm20, zmm20, zmm15
    vmulps zmm5, zmm5, zmm19
    vmulps zmm27, zmm27, zmm19
    vmulps zmm19, zmm20, zmm19
    vaddps zmm5, zmm18, zmm5
    vaddps zmm27, zmm22, zmm27
    vaddps zmm19, zmm15, zmm19
    vandps zmm26, zmm14, zmm26
    vsubps zmm26, zmm26, DWORD PTR [rip+.Lskyasm2_general_G145]{1to16}
    vmulps zmm26, zmm26, DWORD PTR [rip+.Lskyasm2_general_G146]{1to16}
    vmaxps zmm26, zmm26, zmm31
    vminps zmm26, zmm26, zmm28
    vmulps zmm14, zmm26, zmm26
    vmulps zmm26, zmm10, zmm26
    vsubps zmm26, zmm6, zmm26
    vmulps zmm26, zmm14, zmm26
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_general_G147]
    vmulps zmm26, zmm14, zmm26
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_general_G142]
    vsubps zmm14, zmm14, zmm5
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_general_G143]
    vsubps zmm6, zmm6, zmm27
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G144]
    vsubps zmm10, zmm10, zmm19
    vmulps zmm14, zmm14, zmm26
    vmulps zmm6, zmm6, zmm26
    vmulps zmm26, zmm10, zmm26
    vaddps zmm14, zmm5, zmm14
    vaddps zmm6, zmm27, zmm6
    vaddps zmm26, zmm19, zmm26
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_general_G148]
    vsubps zmm19, zmm19, zmm14
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_general_G149]
    vsubps zmm27, zmm27, zmm6
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G150]
    vsubps zmm5, zmm5, zmm26
    vmulps zmm19, zmm19, zmm0
    vmulps zmm27, zmm27, zmm0
    vmulps zmm0, zmm5, zmm0
    vaddps zmm19, zmm14, zmm19
    vaddps zmm27, zmm6, zmm27
    vaddps zmm0, zmm26, zmm0
    vbroadcastss zmm26, DWORD PTR [rip+.Lskyasm2_general_G156]
    vmulps zmm23, zmm26, zmm23
    vbroadcastss zmm26, DWORD PTR [rip+.Lskyasm2_general_G157]
    vaddps zmm23, zmm26, zmm23
    vbroadcastss zmm26, DWORD PTR [rip+.Lskyasm2_general_G158]
    vmulps zmm16, zmm26, zmm16
    vaddps zmm16, zmm23, zmm16
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_general_G159]
    vmulps zmm12, zmm23, zmm12
    vaddps zmm12, zmm16, zmm12
    vmaxps zmm31, zmm12, zmm31
    vminps zmm28, zmm31, zmm28
    vbroadcastss zmm31, DWORD PTR [rip+.Lskyasm2_general_G160]
    vmulps zmm31, zmm31, zmm28
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_general_G161]
    vmulps zmm12, zmm12, zmm28
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_general_G162]
    vmulps zmm28, zmm16, zmm28
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_general_G151]
    vaddps zmm31, zmm16, zmm31
    vaddps zmm12, zmm17, zmm12
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_general_G152]
    vaddps zmm28, zmm17, zmm28
    vmulps zmm25, zmm25, DWORD PTR [rip+.Lskyasm2_general_G166]{1to16}
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_general_G163]
    vsubps zmm17, zmm17, zmm31
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_general_G164]
    vsubps zmm16, zmm16, zmm12
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_general_G165]
    vsubps zmm23, zmm23, zmm28
    vmulps zmm17, zmm17, zmm25
    vmulps zmm16, zmm16, zmm25
    vmulps zmm25, zmm23, zmm25
    vaddps zmm17, zmm31, zmm17
    vaddps zmm16, zmm12, zmm16
    vaddps zmm25, zmm28, zmm25
    vsubps zmm17, zmm17, zmm19
    vsubps zmm16, zmm16, zmm27
    vsubps zmm25, zmm25, zmm0
    vmulps zmm17, zmm17, zmm13
    vmulps zmm16, zmm16, zmm13
    vmulps zmm13, zmm25, zmm13
    vaddps zmm17, zmm19, zmm17
    vaddps zmm16, zmm27, zmm16
    vaddps zmm13, zmm0, zmm13
    vmovaps [r8+704], zmm17
    vmovaps [r8+768], zmm16
    vmovaps [r8+832], zmm13
    ret
.p2align 5
.type .Lskyasm2_general_giant_column16,@function
.Lskyasm2_general_giant_column16:
    test rdx, rdx
    jz .Lskyasm2_general_giant_column_done
    push rbp
    mov rbp, rsp
    and rsp, -64
    sub rsp, .Lskyasm2_general_Gframe
    mov r8, rsp
.p2align 5
.Lskyasm2_general_giant_column_packet:
    vmovups zmm0, [rdi+0]
    vmovaps [r8+0], zmm0
    vmovups zmm0, [rdi+64]
    vmovaps [r8+64], zmm0
    vmovups zmm0, [rdi+128]
    vmovaps [r8+128], zmm0
    call .Lskyasm2_general_giant_column
    vmovups zmm0, [r8+704]
    vmovups [rsi+0], zmm0
    vmovups zmm0, [r8+768]
    vmovups [rsi+64], zmm0
    vmovups zmm0, [r8+832]
    vmovups [rsi+128], zmm0
    vmovups zmm0, [r8+192]
    vmovups [rsi+192], zmm0
    vmovups zmm0, [r8+256]
    vmovups [rsi+256], zmm0
    vmovups zmm0, [r8+320]
    vmovups [rsi+320], zmm0
    vmovups zmm0, [r8+384]
    vmovups [rsi+384], zmm0
    vmovups zmm0, [r8+448]
    vmovups [rsi+448], zmm0
    vmovups zmm0, [r8+512]
    vmovups [rsi+512], zmm0
    vmovups zmm0, [r8+576]
    vmovups [rsi+576], zmm0
    vmovups zmm0, [r8+640]
    vmovups [rsi+640], zmm0
    add rdi, 192
    add rsi, 704
    dec rdx
    jnz .Lskyasm2_general_giant_column_packet
    mov rsp, rbp
    pop rbp
    vzeroupper
.Lskyasm2_general_giant_column_done:
    ret
.size .Lskyasm2_general_giant_column16,.-.Lskyasm2_general_giant_column16
.p2align 5
.type .Lskyasm2_general_giant16,@function
.Lskyasm2_general_giant16:
    test rdx, rdx
    jz .Lskyasm2_general_giant_done
    push rbp
    mov rbp, rsp
    and rsp, -64
    sub rsp, .Lskyasm2_general_Gframe
    mov r8, rsp
.p2align 5
.Lskyasm2_general_giant_packet:
    /* Aurelia::trace. Intersection with the atmosphere and pressure floor. */
    vbroadcastss zmm0, DWORD PTR [rcx+0]
    vmovups zmm1, [rdi+0]
    vmulps zmm2, zmm0, zmm1
    vbroadcastss zmm3, DWORD PTR [rcx+4]
    vmovups zmm4, [rdi+64]
    vmulps zmm5, zmm3, zmm4
    vaddps zmm5, zmm2, zmm5
    vbroadcastss zmm2, DWORD PTR [rcx+8]
    vmovups zmm6, [rdi+128]
    vmulps zmm7, zmm2, zmm6
    vaddps zmm7, zmm5, zmm7
    vxorps zmm7, zmm7, DWORD PTR [rip+.Lskyasm2_general_G17]{1to16}
    vmulps zmm5, zmm1, zmm7
    vmulps zmm8, zmm4, zmm7
    vmulps zmm9, zmm6, zmm7
    vaddps zmm5, zmm0, zmm5
    vaddps zmm8, zmm3, zmm8
    vaddps zmm9, zmm2, zmm9
    vmulps zmm5, zmm5, zmm5
    vmulps zmm8, zmm8, zmm8
    vaddps zmm8, zmm5, zmm8
    vmulps zmm9, zmm9, zmm9
    vaddps zmm9, zmm8, zmm9
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_general_G167]
    vsubps zmm8, zmm8, zmm9
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G18]
    vmaxps zmm8, zmm8, zmm5
    vsqrtps zmm8, zmm8
    vsubps zmm10, zmm7, zmm8
    vmaxps zmm10, zmm5, zmm10
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_general_G168]
    vsubps zmm9, zmm11, zmm9
    vmaxps zmm11, zmm9, zmm5
    vsqrtps zmm11, zmm11
    vsubps zmm11, zmm7, zmm11
    vcmpps k1, zmm5, zmm9, 17
    vcmpps k4, zmm5, zmm7, 17
    kandw k1, k1, k4
    vaddps zmm8, zmm7, zmm8
    vblendmps zmm8{k1}, zmm8, zmm11
    vmovups zmm7, [rdi+448]
    vminps zmm8, zmm8, zmm7
    vcmpps k4, zmm11, zmm7, 17
    kandw k1, k1, k4
    vcmpps k2, zmm10, zmm8, 17
    kortestw k2, k2
    jz .Lskyasm2_general_giant_miss
    vmulps zmm11, zmm1, zmm10
    vmulps zmm9, zmm4, zmm10
    vmulps zmm12, zmm6, zmm10
    vaddps zmm11, zmm0, zmm11
    vaddps zmm9, zmm3, zmm9
    vaddps zmm12, zmm2, zmm12
    vmulps zmm2, zmm11, zmm11
    vmulps zmm3, zmm9, zmm9
    vaddps zmm3, zmm2, zmm3
    vmulps zmm2, zmm12, zmm12
    vaddps zmm2, zmm3, zmm2
    vmaxps zmm2, zmm2, zmm5
    vsqrtps zmm2, zmm2
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_general_G22]
    vdivps zmm2, zmm3, zmm2
    vmulps zmm11, zmm11, zmm2
    vmulps zmm9, zmm9, zmm2
    vmulps zmm2, zmm12, zmm2
    vbroadcastss zmm12, DWORD PTR [rcx+24]
    vmulps zmm1, zmm1, zmm12
    vbroadcastss zmm0, DWORD PTR [rcx+28]
    vmulps zmm4, zmm4, zmm0
    vaddps zmm4, zmm1, zmm4
    vbroadcastss zmm1, DWORD PTR [rcx+32]
    vmulps zmm6, zmm6, zmm1
    vaddps zmm6, zmm4, zmm6
    vminps zmm6, zmm6, zmm3
    vmulps zmm12, zmm11, zmm12
    vmulps zmm0, zmm9, zmm0
    vaddps zmm0, zmm12, zmm0
    vmulps zmm1, zmm2, zmm1
    vaddps zmm1, zmm0, zmm1
    vsubps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_general_G169]{1to16}
    vmulps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_general_G170]{1to16}
    vmaxps zmm1, zmm1, zmm5
    vminps zmm1, zmm1, zmm3
    vmulps zmm0, zmm1, zmm1
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_general_G23]
    vmulps zmm1, zmm2, zmm1
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_general_G24]
    vsubps zmm1, zmm2, zmm1
    vmulps zmm1, zmm0, zmm1
    vmovaps [r8+896], zmm1
    vmovaps [r8+960], zmm6
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_general_G171]
    vsubps zmm6, zmm1, zmm6
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_general_G98]
    vdivps zmm6, zmm1, zmm6
    vmovaps [r8+1024], zmm6
    vmovaps [r8+1088], zmm10
    vmovaps [r8+1152], zmm8
    vmovaps [r8+1216], zmm7
    vmovaps [r8+1280], zmm5
    vmovaps [r8+1344], zmm5
    vmovaps [r8+1408], zmm5
    vmovaps zmm3{k2}{z}, zmm3
    vmovaps [r8+1472], zmm3
    vmovaps [r8+1536], zmm5
    mov eax, 42
.p2align 5
.Lskyasm2_general_giant_march:
    /* k1 = opaque floor, k2 = live lanes, k3 = cloudy lanes. */
    vbroadcastss zmm0, DWORD PTR [rip+.Lskyasm2_general_G85]
    vcmpps k2, zmm0, [r8+1472], 17
    vmovups zmm0, [r8+1088]
    vcmpps k4, zmm0, [r8+1152], 17
    kandw k2, k2, k4
    kortestw k2, k2
    jz .Lskyasm2_general_giant_finish
    vmovups zmm1, [rdi+0]
    vmulps zmm1, zmm1, zmm0
    vmovups zmm2, [rdi+64]
    vmulps zmm2, zmm2, zmm0
    vmovups zmm3, [rdi+128]
    vmulps zmm3, zmm3, zmm0
    vbroadcastss zmm4, DWORD PTR [rcx+0]
    vaddps zmm1, zmm4, zmm1
    vbroadcastss zmm4, DWORD PTR [rcx+4]
    vaddps zmm2, zmm4, zmm2
    vbroadcastss zmm4, DWORD PTR [rcx+8]
    vaddps zmm3, zmm4, zmm3
    vmulps zmm4, zmm1, zmm1
    vmulps zmm5, zmm2, zmm2
    vaddps zmm5, zmm4, zmm5
    vmulps zmm4, zmm3, zmm3
    vaddps zmm4, zmm5, zmm4
    vmaxps zmm4, zmm4, DWORD PTR [rip+.Lskyasm2_general_G18]{1to16}
    vsqrtps zmm4, zmm4
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G22]
    vdivps zmm5, zmm5, zmm4
    vmulps zmm6, zmm1, zmm5
    vmulps zmm7, zmm2, zmm5
    vmulps zmm5, zmm3, zmm5
    vmovaps [r8+1600], zmm1
    vmovaps [r8+1664], zmm2
    vmovaps [r8+1728], zmm3
    vmovaps [r8+0], zmm6
    vmovaps [r8+64], zmm7
    vmovaps [r8+128], zmm5
    vsubps zmm4, zmm4, DWORD PTR [rip+.Lskyasm2_general_G4]{1to16}
    vmovaps [r8+1792], zmm4
    vmulps zmm6, zmm6, DWORD PTR [rcx+24]{1to16}
    vmulps zmm7, zmm7, DWORD PTR [rcx+28]{1to16}
    vaddps zmm7, zmm6, zmm7
    vmulps zmm5, zmm5, DWORD PTR [rcx+32]{1to16}
    vaddps zmm5, zmm7, zmm5
    vmovaps [r8+1856], zmm5
    vmulps zmm0, zmm0, [rdi+192]
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G172]
    vmaxps zmm0, zmm5, zmm0
    vmovaps [r8+1920], zmm0
    call .Lskyasm2_general_giant_column
    /* Aurelia::field for the eye. Always evaluate the two large octave layers. */
    vbroadcastss zmm0, DWORD PTR [rcx+60]
    vmulps zmm0, zmm0, DWORD PTR [rip+.Lskyasm2_general_G173]{1to16}
    vmovups zmm1, [r8+1792]
    vmulps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_general_G174]{1to16}
    vaddps zmm1, zmm0, zmm1
    vmovups zmm0, [r8+192]
    vmulps zmm0, zmm0, zmm1
    vmovups zmm2, [r8+256]
    vmulps zmm2, zmm2, zmm1
    vmovups zmm3, [r8+320]
    vmulps zmm1, zmm3, zmm1
    vmovups zmm3, [r8+1600]
    vaddps zmm0, zmm3, zmm0
    vmovups zmm3, [r8+1664]
    vaddps zmm2, zmm3, zmm2
    vmovups zmm3, [r8+1728]
    vaddps zmm1, zmm3, zmm1
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_general_G175]
    vmulps zmm4, zmm0, zmm3
    vmulps zmm5, zmm2, zmm3
    vmulps zmm3, zmm1, zmm3
    vaddps zmm6, zmm4, DWORD PTR [rip+.Lskyasm2_general_G176]{1to16}
    vaddps zmm7, zmm5, DWORD PTR [rip+.Lskyasm2_general_G177]{1to16}
    vaddps zmm8, zmm3, DWORD PTR [rip+.Lskyasm2_general_G178]{1to16}
    vrndscaleps zmm9, zmm6, 1
    vrndscaleps zmm10, zmm7, 1
    vrndscaleps zmm11, zmm8, 1
    vcvttps2dq zmm12, zmm9
    vcvttps2dq zmm13, zmm10
    vcvttps2dq zmm14, zmm11
    vsubps zmm9, zmm6, zmm9
    vmulps zmm6, zmm9, zmm9
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G23]
    vmulps zmm9, zmm15, zmm9
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_general_G24]
    vsubps zmm9, zmm16, zmm9
    vmulps zmm9, zmm6, zmm9
    vsubps zmm10, zmm7, zmm10
    vmulps zmm7, zmm10, zmm10
    vmulps zmm10, zmm15, zmm10
    vsubps zmm10, zmm16, zmm10
    vmulps zmm10, zmm7, zmm10
    vsubps zmm11, zmm8, zmm11
    vmulps zmm8, zmm11, zmm11
    vmulps zmm11, zmm15, zmm11
    vsubps zmm11, zmm16, zmm11
    vmulps zmm11, zmm8, zmm11
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_general_G61]
    vpmulld zmm12, zmm12, zmm8
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_general_G62]
    vpmulld zmm13, zmm13, zmm7
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_general_G63]
    vpmulld zmm14, zmm14, zmm6
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_general_G64]
    vpaddd zmm12, zmm12, zmm17
    vpaddd zmm14, zmm13, zmm14
    vpaddd zmm14, zmm12, zmm14
    vpaddd zmm12, zmm14, zmm8
    vpaddd zmm13, zmm14, zmm7
    vbroadcastss zmm18, DWORD PTR [rip+.Lskyasm2_general_G65]
    vpaddd zmm19, zmm14, zmm18
    vpsrld zmm20, zmm14, 15
    vpsrld zmm21, zmm12, 15
    vpsrld zmm22, zmm13, 15
    vpsrld zmm23, zmm19, 15
    vpxord zmm20, zmm14, zmm20
    vpxord zmm21, zmm12, zmm21
    vpxord zmm22, zmm13, zmm22
    vpxord zmm23, zmm19, zmm23
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_general_G66]
    vpmulld zmm20, zmm20, zmm19
    vpmulld zmm21, zmm21, zmm19
    vpmulld zmm22, zmm22, zmm19
    vpmulld zmm23, zmm23, zmm19
    vcvtdq2ps zmm20, zmm20
    vcvtdq2ps zmm21, zmm21
    vcvtdq2ps zmm22, zmm22
    vcvtdq2ps zmm23, zmm23
    vsubps zmm21, zmm21, zmm20
    vmulps zmm21, zmm21, zmm9
    vaddps zmm21, zmm20, zmm21
    vsubps zmm23, zmm23, zmm22
    vmulps zmm23, zmm23, zmm9
    vaddps zmm23, zmm22, zmm23
    vsubps zmm23, zmm23, zmm21
    vmulps zmm23, zmm23, zmm10
    vaddps zmm23, zmm21, zmm23
    vpaddd zmm21, zmm14, zmm6
    vbroadcastss zmm22, DWORD PTR [rip+.Lskyasm2_general_G67]
    vpaddd zmm20, zmm14, zmm22
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_general_G68]
    vpaddd zmm12, zmm14, zmm13
    vbroadcastss zmm24, DWORD PTR [rip+.Lskyasm2_general_G69]
    vpaddd zmm14, zmm14, zmm24
    vpsrld zmm25, zmm21, 15
    vpsrld zmm26, zmm20, 15
    vpsrld zmm27, zmm12, 15
    vpsrld zmm28, zmm14, 15
    vpxord zmm25, zmm21, zmm25
    vpxord zmm26, zmm20, zmm26
    vpxord zmm27, zmm12, zmm27
    vpxord zmm28, zmm14, zmm28
    vpmulld zmm25, zmm25, zmm19
    vpmulld zmm26, zmm26, zmm19
    vpmulld zmm27, zmm27, zmm19
    vpmulld zmm28, zmm28, zmm19
    vcvtdq2ps zmm25, zmm25
    vcvtdq2ps zmm26, zmm26
    vcvtdq2ps zmm27, zmm27
    vcvtdq2ps zmm28, zmm28
    vsubps zmm26, zmm26, zmm25
    vmulps zmm26, zmm26, zmm9
    vaddps zmm26, zmm25, zmm26
    vsubps zmm28, zmm28, zmm27
    vmulps zmm9, zmm28, zmm9
    vaddps zmm9, zmm27, zmm9
    vsubps zmm9, zmm9, zmm26
    vmulps zmm10, zmm9, zmm10
    vaddps zmm10, zmm26, zmm10
    vsubps zmm10, zmm10, zmm23
    vmulps zmm11, zmm10, zmm11
    vaddps zmm11, zmm23, zmm11
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_general_G70]
    vmulps zmm11, zmm11, zmm23
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G179]
    vmulps zmm3, zmm3, zmm10
    vmulps zmm4, zmm4, zmm10
    vmulps zmm10, zmm5, zmm10
    vmulps zmm5, zmm11, DWORD PTR [rip+.Lskyasm2_general_G80]{1to16}
    vmulps zmm26, zmm11, DWORD PTR [rip+.Lskyasm2_general_G127]{1to16}
    vmulps zmm9, zmm11, DWORD PTR [rip+.Lskyasm2_general_G180]{1to16}
    vaddps zmm5, zmm3, zmm5
    vaddps zmm26, zmm4, zmm26
    vaddps zmm9, zmm10, zmm9
    vrndscaleps zmm10, zmm5, 1
    vrndscaleps zmm4, zmm26, 1
    vrndscaleps zmm3, zmm9, 1
    vcvttps2dq zmm27, zmm10
    vcvttps2dq zmm28, zmm4
    vcvttps2dq zmm25, zmm3
    vsubps zmm10, zmm5, zmm10
    vmulps zmm5, zmm10, zmm10
    vmulps zmm10, zmm15, zmm10
    vsubps zmm10, zmm16, zmm10
    vmulps zmm10, zmm5, zmm10
    vsubps zmm4, zmm26, zmm4
    vmulps zmm26, zmm4, zmm4
    vmulps zmm4, zmm15, zmm4
    vsubps zmm4, zmm16, zmm4
    vmulps zmm4, zmm26, zmm4
    vsubps zmm3, zmm9, zmm3
    vmulps zmm9, zmm3, zmm3
    vmulps zmm3, zmm15, zmm3
    vsubps zmm3, zmm16, zmm3
    vmulps zmm3, zmm9, zmm3
    vpmulld zmm27, zmm27, zmm8
    vpmulld zmm28, zmm28, zmm7
    vpmulld zmm25, zmm25, zmm6
    vpaddd zmm17, zmm27, zmm17
    vpaddd zmm25, zmm28, zmm25
    vpaddd zmm25, zmm17, zmm25
    vpaddd zmm8, zmm25, zmm8
    vpaddd zmm7, zmm25, zmm7
    vpaddd zmm18, zmm25, zmm18
    vpsrld zmm17, zmm25, 15
    vpsrld zmm28, zmm8, 15
    vpsrld zmm27, zmm7, 15
    vpsrld zmm9, zmm18, 15
    vpxord zmm17, zmm25, zmm17
    vpxord zmm28, zmm8, zmm28
    vpxord zmm27, zmm7, zmm27
    vpxord zmm9, zmm18, zmm9
    vpmulld zmm17, zmm17, zmm19
    vpmulld zmm28, zmm28, zmm19
    vpmulld zmm27, zmm27, zmm19
    vpmulld zmm9, zmm9, zmm19
    vcvtdq2ps zmm17, zmm17
    vcvtdq2ps zmm28, zmm28
    vcvtdq2ps zmm27, zmm27
    vcvtdq2ps zmm9, zmm9
    vsubps zmm28, zmm28, zmm17
    vmulps zmm28, zmm28, zmm10
    vaddps zmm28, zmm17, zmm28
    vsubps zmm9, zmm9, zmm27
    vmulps zmm9, zmm9, zmm10
    vaddps zmm9, zmm27, zmm9
    vsubps zmm9, zmm9, zmm28
    vmulps zmm9, zmm9, zmm4
    vaddps zmm9, zmm28, zmm9
    vpaddd zmm6, zmm25, zmm6
    vpaddd zmm22, zmm25, zmm22
    vpaddd zmm13, zmm25, zmm13
    vpaddd zmm24, zmm25, zmm24
    vpsrld zmm25, zmm6, 15
    vpsrld zmm28, zmm22, 15
    vpsrld zmm27, zmm13, 15
    vpsrld zmm17, zmm24, 15
    vpxord zmm25, zmm6, zmm25
    vpxord zmm28, zmm22, zmm28
    vpxord zmm27, zmm13, zmm27
    vpxord zmm17, zmm24, zmm17
    vpmulld zmm25, zmm25, zmm19
    vpmulld zmm28, zmm28, zmm19
    vpmulld zmm27, zmm27, zmm19
    vpmulld zmm19, zmm17, zmm19
    vcvtdq2ps zmm25, zmm25
    vcvtdq2ps zmm28, zmm28
    vcvtdq2ps zmm27, zmm27
    vcvtdq2ps zmm19, zmm19
    vsubps zmm28, zmm28, zmm25
    vmulps zmm28, zmm28, zmm10
    vaddps zmm28, zmm25, zmm28
    vsubps zmm19, zmm19, zmm27
    vmulps zmm10, zmm19, zmm10
    vaddps zmm10, zmm27, zmm10
    vsubps zmm10, zmm10, zmm28
    vmulps zmm4, zmm10, zmm4
    vaddps zmm4, zmm28, zmm4
    vsubps zmm4, zmm4, zmm9
    vmulps zmm3, zmm4, zmm3
    vaddps zmm3, zmm9, zmm3
    vmulps zmm23, zmm3, zmm23
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_general_G181]
    vmulps zmm3, zmm3, zmm11
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_general_G182]
    vmulps zmm9, zmm9, zmm23
    vaddps zmm9, zmm3, zmm9
    vaddps zmm9, zmm9, DWORD PTR [rip+.Lskyasm2_general_G85]{1to16}
    vmovups zmm3, [r8+1920]
    vsubps zmm3, zmm3, DWORD PTR [rip+.Lskyasm2_general_G183]{1to16}
    vmulps zmm3, zmm3, DWORD PTR [rip+.Lskyasm2_general_G184]{1to16}
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_general_G18]
    vmaxps zmm3, zmm3, zmm4
    vminps zmm3, zmm3, DWORD PTR [rip+.Lskyasm2_general_G22]{1to16}
    vmulps zmm28, zmm3, zmm3
    vmulps zmm3, zmm15, zmm3
    vsubps zmm3, zmm16, zmm3
    vmulps zmm3, zmm28, zmm3
    vmovaps [r8+1984], zmm0
    vmovaps [r8+2048], zmm2
    vmovaps [r8+2112], zmm1
    vmovaps [r8+2176], zmm11
    vmovaps [r8+2240], zmm23
    vmovaps [r8+2304], zmm9
    vmovaps [r8+2368], zmm3
    vcmpps k3, zmm4, zmm3, 17
    kortestw k3, k3
    jz .Lskyasm2_general_giant_no_detail
    /* Subpixel detail uses the original packet-wide width tests. */
    vmovups zmm0, [r8+1984]
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_general_G185]
    vmulps zmm0, zmm0, zmm1
    vmovups zmm2, [r8+2048]
    vmulps zmm2, zmm2, zmm1
    vmovups zmm3, [r8+2112]
    vmulps zmm1, zmm3, zmm1
    vmovups zmm3, [r8+2240]
    vmulps zmm4, zmm3, DWORD PTR [rip+.Lskyasm2_general_G145]{1to16}
    vaddps zmm0, zmm0, [r8+2176]
    vaddps zmm3, zmm2, zmm3
    vaddps zmm4, zmm1, zmm4
    vrndscaleps zmm1, zmm0, 1
    vrndscaleps zmm2, zmm3, 1
    vrndscaleps zmm5, zmm4, 1
    vcvttps2dq zmm6, zmm1
    vcvttps2dq zmm7, zmm2
    vcvttps2dq zmm8, zmm5
    vsubps zmm1, zmm0, zmm1
    vmulps zmm9, zmm1, zmm1
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G23]
    vmulps zmm1, zmm10, zmm1
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_general_G24]
    vsubps zmm1, zmm11, zmm1
    vmulps zmm1, zmm9, zmm1
    vsubps zmm2, zmm3, zmm2
    vmulps zmm9, zmm2, zmm2
    vmulps zmm2, zmm10, zmm2
    vsubps zmm2, zmm11, zmm2
    vmulps zmm2, zmm9, zmm2
    vsubps zmm5, zmm4, zmm5
    vmulps zmm9, zmm5, zmm5
    vmulps zmm5, zmm10, zmm5
    vsubps zmm5, zmm11, zmm5
    vmulps zmm5, zmm9, zmm5
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_general_G61]
    vpmulld zmm6, zmm6, zmm9
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_general_G62]
    vpmulld zmm7, zmm7, zmm12
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_general_G63]
    vpmulld zmm8, zmm8, zmm13
    vpaddd zmm6, zmm6, DWORD PTR [rip+.Lskyasm2_general_G64]{1to16}
    vpaddd zmm8, zmm7, zmm8
    vpaddd zmm8, zmm6, zmm8
    vpaddd zmm9, zmm8, zmm9
    vpaddd zmm12, zmm8, zmm12
    vpaddd zmm6, zmm8, DWORD PTR [rip+.Lskyasm2_general_G65]{1to16}
    vpsrld zmm7, zmm8, 15
    vpsrld zmm14, zmm9, 15
    vpsrld zmm15, zmm12, 15
    vpsrld zmm16, zmm6, 15
    vpxord zmm7, zmm8, zmm7
    vpxord zmm14, zmm9, zmm14
    vpxord zmm15, zmm12, zmm15
    vpxord zmm16, zmm6, zmm16
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_general_G66]
    vpmulld zmm7, zmm7, zmm6
    vpmulld zmm14, zmm14, zmm6
    vpmulld zmm15, zmm15, zmm6
    vpmulld zmm16, zmm16, zmm6
    vcvtdq2ps zmm7, zmm7
    vcvtdq2ps zmm14, zmm14
    vcvtdq2ps zmm15, zmm15
    vcvtdq2ps zmm16, zmm16
    vsubps zmm14, zmm14, zmm7
    vmulps zmm14, zmm14, zmm1
    vaddps zmm14, zmm7, zmm14
    vsubps zmm16, zmm16, zmm15
    vmulps zmm16, zmm16, zmm1
    vaddps zmm16, zmm15, zmm16
    vsubps zmm16, zmm16, zmm14
    vmulps zmm16, zmm16, zmm2
    vaddps zmm16, zmm14, zmm16
    vpaddd zmm13, zmm8, zmm13
    vpaddd zmm14, zmm8, DWORD PTR [rip+.Lskyasm2_general_G67]{1to16}
    vpaddd zmm15, zmm8, DWORD PTR [rip+.Lskyasm2_general_G68]{1to16}
    vpaddd zmm8, zmm8, DWORD PTR [rip+.Lskyasm2_general_G69]{1to16}
    vpsrld zmm7, zmm13, 15
    vpsrld zmm12, zmm14, 15
    vpsrld zmm9, zmm15, 15
    vpsrld zmm17, zmm8, 15
    vpxord zmm7, zmm13, zmm7
    vpxord zmm12, zmm14, zmm12
    vpxord zmm9, zmm15, zmm9
    vpxord zmm17, zmm8, zmm17
    vpmulld zmm7, zmm7, zmm6
    vpmulld zmm12, zmm12, zmm6
    vpmulld zmm9, zmm9, zmm6
    vpmulld zmm6, zmm17, zmm6
    vcvtdq2ps zmm7, zmm7
    vcvtdq2ps zmm12, zmm12
    vcvtdq2ps zmm9, zmm9
    vcvtdq2ps zmm6, zmm6
    vsubps zmm12, zmm12, zmm7
    vmulps zmm12, zmm12, zmm1
    vaddps zmm12, zmm7, zmm12
    vsubps zmm6, zmm6, zmm9
    vmulps zmm1, zmm6, zmm1
    vaddps zmm1, zmm9, zmm1
    vsubps zmm1, zmm1, zmm12
    vmulps zmm2, zmm1, zmm2
    vaddps zmm2, zmm12, zmm2
    vsubps zmm2, zmm2, zmm16
    vmulps zmm5, zmm2, zmm5
    vaddps zmm5, zmm16, zmm5
    vmulps zmm5, zmm5, DWORD PTR [rip+.Lskyasm2_general_G70]{1to16}
    vmovups zmm16, [r8+1920]
    vsubps zmm16, zmm16, DWORD PTR [rip+.Lskyasm2_general_G186]{1to16}
    vmulps zmm16, zmm16, DWORD PTR [rip+.Lskyasm2_general_G187]{1to16}
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_general_G18]
    vmaxps zmm16, zmm16, zmm2
    vminps zmm16, zmm16, DWORD PTR [rip+.Lskyasm2_general_G22]{1to16}
    vmulps zmm12, zmm16, zmm16
    vmulps zmm16, zmm10, zmm16
    vsubps zmm16, zmm11, zmm16
    vmulps zmm16, zmm12, zmm16
    vmovaps [r8+2432], zmm0
    vmovaps [r8+2496], zmm3
    vmovaps [r8+2560], zmm4
    vmovaps [r8+2624], zmm5
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_general_G188]
    vmulps zmm5, zmm4, zmm5
    vmovaps [r8+2688], zmm5
    vmovaps [r8+2752], zmm16
    vcmpps k3, zmm2, zmm16, 17
    kortestw k3, k3
    jz .Lskyasm2_general_giant_no_micro
    vmovups zmm0, [r8+2560]
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_general_G189]
    vmulps zmm2, zmm0, zmm1
    vmovups zmm3, [r8+2432]
    vmulps zmm4, zmm3, zmm1
    vmovups zmm5, [r8+2496]
    vmulps zmm1, zmm5, zmm1
    vaddps zmm2, zmm2, [r8+2240]
    vaddps zmm4, zmm4, [r8+2176]
    vaddps zmm1, zmm1, [r8+2624]
    vrndscaleps zmm6, zmm2, 1
    vrndscaleps zmm7, zmm4, 1
    vrndscaleps zmm8, zmm1, 1
    vcvttps2dq zmm9, zmm6
    vcvttps2dq zmm10, zmm7
    vcvttps2dq zmm11, zmm8
    vsubps zmm6, zmm2, zmm6
    vmulps zmm2, zmm6, zmm6
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_general_G23]
    vmulps zmm6, zmm12, zmm6
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_general_G24]
    vsubps zmm6, zmm13, zmm6
    vmulps zmm6, zmm2, zmm6
    vsubps zmm7, zmm4, zmm7
    vmulps zmm4, zmm7, zmm7
    vmulps zmm7, zmm12, zmm7
    vsubps zmm7, zmm13, zmm7
    vmulps zmm7, zmm4, zmm7
    vsubps zmm8, zmm1, zmm8
    vmulps zmm1, zmm8, zmm8
    vmulps zmm8, zmm12, zmm8
    vsubps zmm8, zmm13, zmm8
    vmulps zmm8, zmm1, zmm8
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_general_G61]
    vpmulld zmm9, zmm9, zmm1
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_general_G62]
    vpmulld zmm10, zmm10, zmm4
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_general_G63]
    vpmulld zmm11, zmm11, zmm2
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_general_G64]
    vpaddd zmm9, zmm9, zmm14
    vpaddd zmm11, zmm10, zmm11
    vpaddd zmm11, zmm9, zmm11
    vpaddd zmm9, zmm11, zmm1
    vpaddd zmm10, zmm11, zmm4
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G65]
    vpaddd zmm16, zmm11, zmm15
    vpsrld zmm17, zmm11, 15
    vpsrld zmm18, zmm9, 15
    vpsrld zmm19, zmm10, 15
    vpsrld zmm20, zmm16, 15
    vpxord zmm17, zmm11, zmm17
    vpxord zmm18, zmm9, zmm18
    vpxord zmm19, zmm10, zmm19
    vpxord zmm20, zmm16, zmm20
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_general_G66]
    vpmulld zmm17, zmm17, zmm16
    vpmulld zmm18, zmm18, zmm16
    vpmulld zmm19, zmm19, zmm16
    vpmulld zmm20, zmm20, zmm16
    vcvtdq2ps zmm17, zmm17
    vcvtdq2ps zmm18, zmm18
    vcvtdq2ps zmm19, zmm19
    vcvtdq2ps zmm20, zmm20
    vsubps zmm18, zmm18, zmm17
    vmulps zmm18, zmm18, zmm6
    vaddps zmm18, zmm17, zmm18
    vsubps zmm20, zmm20, zmm19
    vmulps zmm20, zmm20, zmm6
    vaddps zmm20, zmm19, zmm20
    vsubps zmm20, zmm20, zmm18
    vmulps zmm20, zmm20, zmm7
    vaddps zmm20, zmm18, zmm20
    vpaddd zmm18, zmm11, zmm2
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_general_G67]
    vpaddd zmm17, zmm11, zmm19
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G68]
    vpaddd zmm9, zmm11, zmm10
    vbroadcastss zmm21, DWORD PTR [rip+.Lskyasm2_general_G69]
    vpaddd zmm11, zmm11, zmm21
    vpsrld zmm22, zmm18, 15
    vpsrld zmm23, zmm17, 15
    vpsrld zmm24, zmm9, 15
    vpsrld zmm25, zmm11, 15
    vpxord zmm22, zmm18, zmm22
    vpxord zmm23, zmm17, zmm23
    vpxord zmm24, zmm9, zmm24
    vpxord zmm25, zmm11, zmm25
    vpmulld zmm22, zmm22, zmm16
    vpmulld zmm23, zmm23, zmm16
    vpmulld zmm24, zmm24, zmm16
    vpmulld zmm25, zmm25, zmm16
    vcvtdq2ps zmm22, zmm22
    vcvtdq2ps zmm23, zmm23
    vcvtdq2ps zmm24, zmm24
    vcvtdq2ps zmm25, zmm25
    vsubps zmm23, zmm23, zmm22
    vmulps zmm23, zmm23, zmm6
    vaddps zmm23, zmm22, zmm23
    vsubps zmm25, zmm25, zmm24
    vmulps zmm6, zmm25, zmm6
    vaddps zmm6, zmm24, zmm6
    vsubps zmm6, zmm6, zmm23
    vmulps zmm7, zmm6, zmm7
    vaddps zmm7, zmm23, zmm7
    vsubps zmm7, zmm7, zmm20
    vmulps zmm8, zmm7, zmm8
    vaddps zmm8, zmm20, zmm8
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_general_G70]
    vmulps zmm8, zmm8, zmm20
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_general_G190]
    vmulps zmm3, zmm3, zmm7
    vmulps zmm5, zmm5, zmm7
    vmulps zmm7, zmm0, zmm7
    vrndscaleps zmm0, zmm3, 1
    vrndscaleps zmm23, zmm5, 1
    vrndscaleps zmm6, zmm7, 1
    vcvttps2dq zmm24, zmm0
    vcvttps2dq zmm25, zmm23
    vcvttps2dq zmm22, zmm6
    vsubps zmm0, zmm3, zmm0
    vmulps zmm3, zmm0, zmm0
    vmulps zmm0, zmm12, zmm0
    vsubps zmm0, zmm13, zmm0
    vmulps zmm0, zmm3, zmm0
    vsubps zmm23, zmm5, zmm23
    vmulps zmm5, zmm23, zmm23
    vmulps zmm23, zmm12, zmm23
    vsubps zmm23, zmm13, zmm23
    vmulps zmm23, zmm5, zmm23
    vsubps zmm6, zmm7, zmm6
    vmulps zmm7, zmm6, zmm6
    vmulps zmm6, zmm12, zmm6
    vsubps zmm6, zmm13, zmm6
    vmulps zmm6, zmm7, zmm6
    vpmulld zmm24, zmm24, zmm1
    vpmulld zmm25, zmm25, zmm4
    vpmulld zmm22, zmm22, zmm2
    vpaddd zmm14, zmm24, zmm14
    vpaddd zmm22, zmm25, zmm22
    vpaddd zmm22, zmm14, zmm22
    vpaddd zmm1, zmm22, zmm1
    vpaddd zmm4, zmm22, zmm4
    vpaddd zmm15, zmm22, zmm15
    vpsrld zmm14, zmm22, 15
    vpsrld zmm25, zmm1, 15
    vpsrld zmm24, zmm4, 15
    vpsrld zmm7, zmm15, 15
    vpxord zmm14, zmm22, zmm14
    vpxord zmm25, zmm1, zmm25
    vpxord zmm24, zmm4, zmm24
    vpxord zmm7, zmm15, zmm7
    vpmulld zmm14, zmm14, zmm16
    vpmulld zmm25, zmm25, zmm16
    vpmulld zmm24, zmm24, zmm16
    vpmulld zmm7, zmm7, zmm16
    vcvtdq2ps zmm14, zmm14
    vcvtdq2ps zmm25, zmm25
    vcvtdq2ps zmm24, zmm24
    vcvtdq2ps zmm7, zmm7
    vsubps zmm25, zmm25, zmm14
    vmulps zmm25, zmm25, zmm0
    vaddps zmm25, zmm14, zmm25
    vsubps zmm7, zmm7, zmm24
    vmulps zmm7, zmm7, zmm0
    vaddps zmm7, zmm24, zmm7
    vsubps zmm7, zmm7, zmm25
    vmulps zmm7, zmm7, zmm23
    vaddps zmm7, zmm25, zmm7
    vpaddd zmm2, zmm22, zmm2
    vpaddd zmm19, zmm22, zmm19
    vpaddd zmm10, zmm22, zmm10
    vpaddd zmm21, zmm22, zmm21
    vpsrld zmm22, zmm2, 15
    vpsrld zmm25, zmm19, 15
    vpsrld zmm24, zmm10, 15
    vpsrld zmm14, zmm21, 15
    vpxord zmm22, zmm2, zmm22
    vpxord zmm25, zmm19, zmm25
    vpxord zmm24, zmm10, zmm24
    vpxord zmm14, zmm21, zmm14
    vpmulld zmm22, zmm22, zmm16
    vpmulld zmm25, zmm25, zmm16
    vpmulld zmm24, zmm24, zmm16
    vpmulld zmm16, zmm14, zmm16
    vcvtdq2ps zmm22, zmm22
    vcvtdq2ps zmm25, zmm25
    vcvtdq2ps zmm24, zmm24
    vcvtdq2ps zmm16, zmm16
    vsubps zmm25, zmm25, zmm22
    vmulps zmm25, zmm25, zmm0
    vaddps zmm25, zmm22, zmm25
    vsubps zmm16, zmm16, zmm24
    vmulps zmm0, zmm16, zmm0
    vaddps zmm0, zmm24, zmm0
    vsubps zmm0, zmm0, zmm25
    vmulps zmm23, zmm0, zmm23
    vaddps zmm23, zmm25, zmm23
    vsubps zmm23, zmm23, zmm7
    vmulps zmm6, zmm23, zmm6
    vaddps zmm6, zmm7, zmm6
    vmulps zmm20, zmm6, zmm20
    vmulps zmm8, zmm8, DWORD PTR [rip+.Lskyasm2_general_G191]{1to16}
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_general_G192]
    vmulps zmm20, zmm6, zmm20
    vaddps zmm20, zmm8, zmm20
    vmovups zmm8, [r8+2752]
    vmulps zmm20, zmm8, zmm20
    vmovups zmm8, [r8+2688]
    vaddps zmm20, zmm8, zmm20
    vmovaps [r8+2688], zmm20
.Lskyasm2_general_giant_no_micro:
    vmovups zmm0, [r8+2240]
    vandps zmm0, zmm0, DWORD PTR [rip+.Lskyasm2_general_G3]{1to16}
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_general_G193]
    vmulps zmm0, zmm1, zmm0
    vmovups zmm1, [r8+2688]
    vsubps zmm0, zmm1, zmm0
    vmovups zmm1, [r8+2368]
    vmulps zmm0, zmm1, zmm0
    vmovups zmm1, [r8+2304]
    vaddps zmm0, zmm1, zmm0
    vmovaps [r8+2304], zmm0
.Lskyasm2_general_giant_no_detail:
    vmovups zmm0, [r8+1792]
    vsubps zmm1, zmm0, [r8+384]
    vsubps zmm1, zmm1, [r8+2304]
    vsubps zmm2, zmm1, DWORD PTR [rip+.Lskyasm2_general_G194]{1to16}
    vmulps zmm2, zmm2, DWORD PTR [rip+.Lskyasm2_general_G195]{1to16}
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_general_G18]
    vmaxps zmm2, zmm2, zmm3
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_general_G22]
    vminps zmm2, zmm2, zmm4
    vmulps zmm5, zmm2, zmm2
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_general_G23]
    vmulps zmm2, zmm6, zmm2
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_general_G24]
    vsubps zmm2, zmm7, zmm2
    vmulps zmm2, zmm5, zmm2
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G196]
    vmovups zmm8, [r8+2176]
    vmulps zmm5, zmm5, zmm8
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_general_G197]
    vaddps zmm5, zmm9, zmm5
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_general_G198]
    vmovups zmm10, [r8+2240]
    vmulps zmm9, zmm9, zmm10
    vaddps zmm9, zmm5, zmm9
    vmulps zmm9, zmm2, zmm9
    vsubps zmm2, zmm0, DWORD PTR [rip+.Lskyasm2_general_G199]{1to16}
    vmulps zmm2, zmm2, DWORD PTR [rip+.Lskyasm2_general_G200]{1to16}
    vmaxps zmm2, zmm2, zmm3
    vminps zmm2, zmm2, zmm4
    vmulps zmm5, zmm2, zmm2
    vmulps zmm2, zmm6, zmm2
    vsubps zmm2, zmm7, zmm2
    vmulps zmm2, zmm5, zmm2
    vaddps zmm2, zmm9, zmm2
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_general_G201]
    vmulps zmm8, zmm9, zmm8
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_general_G202]
    vaddps zmm8, zmm9, zmm8
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_general_G71]
    vmulps zmm10, zmm9, zmm10
    vaddps zmm10, zmm8, zmm10
    vmaxps zmm10, zmm10, zmm3
    vminps zmm10, zmm10, zmm4
    vmovaps [r8+2816], zmm1
    vmovaps [r8+2880], zmm2
    vmovaps [r8+2944], zmm10
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G203]
    vcmpps k3, zmm10, zmm2, 17
    kandw k3, k3, k2
    /* Distance-based step and molecular haze to the next position. */
    vmovups zmm2, [r8+1920]
    vmulps zmm2, zmm2, DWORD PTR [rip+.Lskyasm2_general_G204]{1to16}
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G205]
    vminps zmm2, zmm10, zmm2
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G206]
    vaddps zmm2, zmm10, zmm2
    vmulps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_general_G207]{1to16}
    vmaxps zmm1, zmm2, zmm1
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_general_G208]
    vminps zmm1, zmm2, zmm1
    vmovups zmm2, [r8+1152]
    vsubps zmm2, zmm2, [r8+1088]
    vmaxps zmm2, zmm3, zmm2
    vminps zmm2, zmm1, zmm2
    vmovaps zmm2{k2}{z}, zmm2
    vmovaps [r8+3008], zmm2
    vsubps zmm1, zmm0, DWORD PTR [rip+.Lskyasm2_general_G209]{1to16}
    vmulps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_general_G210]{1to16}
    vmaxps zmm1, zmm1, zmm3
    vminps zmm1, zmm1, zmm4
    vmulps zmm10, zmm1, zmm1
    vmulps zmm1, zmm6, zmm1
    vsubps zmm1, zmm7, zmm1
    vmulps zmm1, zmm10, zmm1
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G211]
    vmulps zmm1, zmm10, zmm1
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G45]
    vaddps zmm1, zmm10, zmm1
    vsubps zmm10, zmm0, DWORD PTR [rip+.Lskyasm2_general_G212]{1to16}
    vmulps zmm10, zmm10, DWORD PTR [rip+.Lskyasm2_general_G213]{1to16}
    vmaxps zmm10, zmm10, zmm3
    vminps zmm10, zmm10, zmm4
    vmulps zmm8, zmm10, zmm10
    vmulps zmm10, zmm6, zmm10
    vsubps zmm10, zmm7, zmm10
    vmulps zmm10, zmm8, zmm10
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_general_G214]
    vmulps zmm10, zmm8, zmm10
    vaddps zmm10, zmm1, zmm10
    vsubps zmm1, zmm0, DWORD PTR [rip+.Lskyasm2_general_G215]{1to16}
    vmulps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_general_G216]{1to16}
    vmaxps zmm1, zmm1, zmm3
    vminps zmm1, zmm1, zmm4
    vmulps zmm8, zmm1, zmm1
    vmulps zmm1, zmm6, zmm1
    vsubps zmm1, zmm7, zmm1
    vmulps zmm1, zmm8, zmm1
    vmulps zmm1, zmm10, zmm1
    vmulps zmm1, zmm2, zmm1
    vmaxps zmm1, zmm1, zmm3
    vmulps zmm2, zmm1, DWORD PTR [rip+.Lskyasm2_general_G217]{1to16}
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G74]
    vaddps zmm2, zmm10, zmm2
    vmulps zmm2, zmm1, zmm2
    vaddps zmm2, zmm4, zmm2
    vmulps zmm2, zmm1, zmm2
    vaddps zmm2, zmm4, zmm2
    vdivps zmm2, zmm4, zmm2
    vsubps zmm0, zmm0, DWORD PTR [rip+.Lskyasm2_general_G218]{1to16}
    vmulps zmm0, zmm0, DWORD PTR [rip+.Lskyasm2_general_G219]{1to16}
    vmaxps zmm0, zmm0, zmm3
    vminps zmm0, zmm0, zmm4
    vmulps zmm1, zmm0, zmm0
    vmulps zmm0, zmm6, zmm0
    vsubps zmm0, zmm7, zmm0
    vmulps zmm0, zmm1, zmm0
    vmovups zmm1, [r8+1856]
    vsubps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_general_G220]{1to16}
    vmulps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_general_G221]{1to16}
    vmaxps zmm3, zmm1, zmm3
    vminps zmm3, zmm3, zmm4
    vmulps zmm1, zmm3, zmm3
    vmulps zmm3, zmm6, zmm3
    vsubps zmm3, zmm7, zmm3
    vmulps zmm3, zmm1, zmm3
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_general_G222]
    vmulps zmm1, zmm1, [rdi+512]
    vsubps zmm1, zmm4, zmm1
    vmulps zmm1, zmm3, zmm1
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_general_G227]
    vmulps zmm3, zmm3, zmm1
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_general_G228]
    vmulps zmm7, zmm7, zmm1
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_general_G229]
    vmulps zmm6, zmm6, zmm1
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G223]
    vaddps zmm3, zmm10, zmm3
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G224]
    vaddps zmm7, zmm10, zmm7
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G225]
    vaddps zmm6, zmm10, zmm6
    vmulps zmm1, zmm1, [r8+1024]
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G230]
    vmulps zmm10, zmm10, zmm1
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_general_G231]
    vmulps zmm8, zmm8, zmm1
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_general_G232]
    vmulps zmm1, zmm9, zmm1
    vaddps zmm10, zmm3, zmm10
    vaddps zmm8, zmm7, zmm8
    vaddps zmm1, zmm6, zmm1
    vmulps zmm0, zmm0, DWORD PTR [rip+.Lskyasm2_general_G234]{1to16}
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_general_G112]
    vsubps zmm6, zmm6, zmm10
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_general_G233]
    vsubps zmm7, zmm7, zmm8
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_general_G96]
    vsubps zmm3, zmm3, zmm1
    vmulps zmm6, zmm6, zmm0
    vmulps zmm7, zmm7, zmm0
    vmulps zmm0, zmm3, zmm0
    vaddps zmm6, zmm10, zmm6
    vaddps zmm7, zmm8, zmm7
    vaddps zmm0, zmm1, zmm0
    vsubps zmm4, zmm4, zmm2
    vmovups zmm1, [r8+1472]
    vmulps zmm4, zmm1, zmm4
    vmulps zmm6, zmm6, zmm4
    vmulps zmm7, zmm7, zmm4
    vmulps zmm0, zmm0, zmm4
    vmovups zmm8, [r8+1280]
    vaddps zmm6, zmm8, zmm6
    vmovups zmm8, [r8+1344]
    vaddps zmm7, zmm8, zmm7
    vmovups zmm8, [r8+1408]
    vaddps zmm0, zmm8, zmm0
    vmovaps [r8+1280], zmm6
    vmovaps [r8+1344], zmm7
    vmovaps [r8+1408], zmm0
    vmovups zmm0, [r8+1536]
    vaddps zmm4, zmm0, zmm4
    vmovaps [r8+1536], zmm4
    vmulps zmm2, zmm1, zmm2
    vmovaps [r8+1472], zmm2
    kortestw k3, k3
    jz .Lskyasm2_general_giant_next
    /* Aurelia::lightAt. Three optical paths through the same condensate. */
    vbroadcastss zmm0, DWORD PTR [rcx+24]
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_general_G186]
    vmulps zmm2, zmm0, zmm1
    vbroadcastss zmm3, DWORD PTR [rcx+28]
    vmulps zmm4, zmm3, zmm1
    vbroadcastss zmm5, DWORD PTR [rcx+32]
    vmulps zmm1, zmm5, zmm1
    vmovups zmm6, [r8+1600]
    vaddps zmm2, zmm6, zmm2
    vmovups zmm7, [r8+1664]
    vaddps zmm4, zmm7, zmm4
    vmovups zmm8, [r8+1728]
    vaddps zmm1, zmm8, zmm1
    vmulps zmm9, zmm2, zmm2
    vmulps zmm10, zmm4, zmm4
    vaddps zmm10, zmm9, zmm10
    vmulps zmm9, zmm1, zmm1
    vaddps zmm9, zmm10, zmm9
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G18]
    vmaxps zmm9, zmm9, zmm10
    vsqrtps zmm9, zmm9
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_general_G4]
    vsubps zmm9, zmm9, zmm11
    vbroadcastss zmm12, DWORD PTR [rcx+60]
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_general_G173]
    vmulps zmm14, zmm12, zmm13
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G174]
    vmulps zmm16, zmm9, zmm15
    vaddps zmm16, zmm14, zmm16
    vmovups zmm14, [r8+192]
    vmulps zmm17, zmm14, zmm16
    vmovups zmm18, [r8+256]
    vmulps zmm19, zmm18, zmm16
    vmovups zmm20, [r8+320]
    vmulps zmm16, zmm20, zmm16
    vaddps zmm17, zmm2, zmm17
    vaddps zmm19, zmm4, zmm19
    vaddps zmm16, zmm1, zmm16
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_general_G175]
    vmulps zmm17, zmm17, zmm1
    vmulps zmm19, zmm19, zmm1
    vmulps zmm16, zmm16, zmm1
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_general_G176]
    vaddps zmm2, zmm17, zmm4
    vbroadcastss zmm21, DWORD PTR [rip+.Lskyasm2_general_G177]
    vaddps zmm22, zmm19, zmm21
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_general_G178]
    vaddps zmm24, zmm16, zmm23
    vrndscaleps zmm25, zmm2, 1
    vrndscaleps zmm26, zmm22, 1
    vrndscaleps zmm27, zmm24, 1
    vcvttps2dq zmm28, zmm25
    vcvttps2dq zmm29, zmm26
    vcvttps2dq zmm30, zmm27
    vsubps zmm25, zmm2, zmm25
    vmulps zmm2, zmm25, zmm25
    vbroadcastss zmm31, DWORD PTR [rip+.Lskyasm2_general_G23]
    vmulps zmm25, zmm31, zmm25
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_general_G24]
    vsubps zmm25, zmm23, zmm25
    vmulps zmm25, zmm2, zmm25
    vsubps zmm26, zmm22, zmm26
    vmulps zmm22, zmm26, zmm26
    vmulps zmm26, zmm31, zmm26
    vsubps zmm26, zmm23, zmm26
    vmulps zmm26, zmm22, zmm26
    vsubps zmm27, zmm24, zmm27
    vmulps zmm24, zmm27, zmm27
    vmulps zmm27, zmm31, zmm27
    vsubps zmm27, zmm23, zmm27
    vmulps zmm27, zmm24, zmm27
    vbroadcastss zmm24, DWORD PTR [rip+.Lskyasm2_general_G61]
    vpmulld zmm28, zmm28, zmm24
    vbroadcastss zmm22, DWORD PTR [rip+.Lskyasm2_general_G62]
    vpmulld zmm29, zmm29, zmm22
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_general_G63]
    vpmulld zmm30, zmm30, zmm2
    vbroadcastss zmm21, DWORD PTR [rip+.Lskyasm2_general_G64]
    vpaddd zmm28, zmm28, zmm21
    vpaddd zmm30, zmm29, zmm30
    vpaddd zmm30, zmm28, zmm30
    vpaddd zmm28, zmm30, zmm24
    vpaddd zmm29, zmm30, zmm22
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_general_G65]
    vpaddd zmm1, zmm30, zmm4
    vpsrld zmm20, zmm30, 15
    vpsrld zmm18, zmm28, 15
    vpsrld zmm14, zmm29, 15
    vpsrld zmm15, zmm1, 15
    vpxord zmm20, zmm30, zmm20
    vpxord zmm18, zmm28, zmm18
    vpxord zmm14, zmm29, zmm14
    vpxord zmm15, zmm1, zmm15
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_general_G66]
    vpmulld zmm20, zmm20, zmm1
    vpmulld zmm18, zmm18, zmm1
    vpmulld zmm14, zmm14, zmm1
    vpmulld zmm15, zmm15, zmm1
    vcvtdq2ps zmm20, zmm20
    vcvtdq2ps zmm18, zmm18
    vcvtdq2ps zmm14, zmm14
    vcvtdq2ps zmm15, zmm15
    vsubps zmm18, zmm18, zmm20
    vmulps zmm18, zmm18, zmm25
    vaddps zmm18, zmm20, zmm18
    vsubps zmm15, zmm15, zmm14
    vmulps zmm15, zmm15, zmm25
    vaddps zmm15, zmm14, zmm15
    vsubps zmm15, zmm15, zmm18
    vmulps zmm15, zmm15, zmm26
    vaddps zmm15, zmm18, zmm15
    vpaddd zmm18, zmm30, zmm2
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_general_G67]
    vpaddd zmm20, zmm30, zmm14
    vbroadcastss zmm29, DWORD PTR [rip+.Lskyasm2_general_G68]
    vpaddd zmm28, zmm30, zmm29
    vbroadcastss zmm12, DWORD PTR [rip+.Lskyasm2_general_G69]
    vpaddd zmm30, zmm30, zmm12
    vpsrld zmm13, zmm18, 15
    vpsrld zmm11, zmm20, 15
    vpsrld zmm8, zmm28, 15
    vpsrld zmm7, zmm30, 15
    vpxord zmm13, zmm18, zmm13
    vpxord zmm11, zmm20, zmm11
    vpxord zmm8, zmm28, zmm8
    vpxord zmm7, zmm30, zmm7
    vpmulld zmm13, zmm13, zmm1
    vpmulld zmm11, zmm11, zmm1
    vpmulld zmm8, zmm8, zmm1
    vpmulld zmm7, zmm7, zmm1
    vcvtdq2ps zmm13, zmm13
    vcvtdq2ps zmm11, zmm11
    vcvtdq2ps zmm8, zmm8
    vcvtdq2ps zmm7, zmm7
    vsubps zmm11, zmm11, zmm13
    vmulps zmm11, zmm11, zmm25
    vaddps zmm11, zmm13, zmm11
    vsubps zmm7, zmm7, zmm8
    vmulps zmm25, zmm7, zmm25
    vaddps zmm25, zmm8, zmm25
    vsubps zmm25, zmm25, zmm11
    vmulps zmm26, zmm25, zmm26
    vaddps zmm26, zmm11, zmm26
    vsubps zmm26, zmm26, zmm15
    vmulps zmm27, zmm26, zmm27
    vaddps zmm27, zmm15, zmm27
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G70]
    vmulps zmm27, zmm27, zmm15
    vbroadcastss zmm26, DWORD PTR [rip+.Lskyasm2_general_G179]
    vmulps zmm16, zmm16, zmm26
    vmulps zmm17, zmm17, zmm26
    vmulps zmm19, zmm19, zmm26
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_general_G80]
    vmulps zmm25, zmm27, zmm11
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_general_G127]
    vmulps zmm7, zmm27, zmm8
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_general_G180]
    vmulps zmm30, zmm27, zmm13
    vaddps zmm25, zmm16, zmm25
    vaddps zmm7, zmm17, zmm7
    vaddps zmm30, zmm19, zmm30
    vrndscaleps zmm19, zmm25, 1
    vrndscaleps zmm17, zmm7, 1
    vrndscaleps zmm16, zmm30, 1
    vcvttps2dq zmm28, zmm19
    vcvttps2dq zmm20, zmm17
    vcvttps2dq zmm18, zmm16
    vsubps zmm19, zmm25, zmm19
    vmulps zmm25, zmm19, zmm19
    vmulps zmm19, zmm31, zmm19
    vsubps zmm19, zmm23, zmm19
    vmulps zmm19, zmm25, zmm19
    vsubps zmm17, zmm7, zmm17
    vmulps zmm7, zmm17, zmm17
    vmulps zmm17, zmm31, zmm17
    vsubps zmm17, zmm23, zmm17
    vmulps zmm17, zmm7, zmm17
    vsubps zmm16, zmm30, zmm16
    vmulps zmm30, zmm16, zmm16
    vmulps zmm16, zmm31, zmm16
    vsubps zmm16, zmm23, zmm16
    vmulps zmm16, zmm30, zmm16
    vpmulld zmm28, zmm28, zmm24
    vpmulld zmm20, zmm20, zmm22
    vpmulld zmm18, zmm18, zmm2
    vpaddd zmm28, zmm28, zmm21
    vpaddd zmm18, zmm20, zmm18
    vpaddd zmm18, zmm28, zmm18
    vpaddd zmm28, zmm18, zmm24
    vpaddd zmm20, zmm18, zmm22
    vpaddd zmm30, zmm18, zmm4
    vpsrld zmm7, zmm18, 15
    vpsrld zmm25, zmm28, 15
    vpsrld zmm13, zmm20, 15
    vpsrld zmm8, zmm30, 15
    vpxord zmm7, zmm18, zmm7
    vpxord zmm25, zmm28, zmm25
    vpxord zmm13, zmm20, zmm13
    vpxord zmm8, zmm30, zmm8
    vpmulld zmm7, zmm7, zmm1
    vpmulld zmm25, zmm25, zmm1
    vpmulld zmm13, zmm13, zmm1
    vpmulld zmm8, zmm8, zmm1
    vcvtdq2ps zmm7, zmm7
    vcvtdq2ps zmm25, zmm25
    vcvtdq2ps zmm13, zmm13
    vcvtdq2ps zmm8, zmm8
    vsubps zmm25, zmm25, zmm7
    vmulps zmm25, zmm25, zmm19
    vaddps zmm25, zmm7, zmm25
    vsubps zmm8, zmm8, zmm13
    vmulps zmm8, zmm8, zmm19
    vaddps zmm8, zmm13, zmm8
    vsubps zmm8, zmm8, zmm25
    vmulps zmm8, zmm8, zmm17
    vaddps zmm8, zmm25, zmm8
    vpaddd zmm25, zmm18, zmm2
    vpaddd zmm13, zmm18, zmm14
    vpaddd zmm7, zmm18, zmm29
    vpaddd zmm18, zmm18, zmm12
    vpsrld zmm30, zmm25, 15
    vpsrld zmm20, zmm13, 15
    vpsrld zmm28, zmm7, 15
    vpsrld zmm11, zmm18, 15
    vpxord zmm30, zmm25, zmm30
    vpxord zmm20, zmm13, zmm20
    vpxord zmm28, zmm7, zmm28
    vpxord zmm11, zmm18, zmm11
    vpmulld zmm30, zmm30, zmm1
    vpmulld zmm20, zmm20, zmm1
    vpmulld zmm28, zmm28, zmm1
    vpmulld zmm11, zmm11, zmm1
    vcvtdq2ps zmm30, zmm30
    vcvtdq2ps zmm20, zmm20
    vcvtdq2ps zmm28, zmm28
    vcvtdq2ps zmm11, zmm11
    vsubps zmm20, zmm20, zmm30
    vmulps zmm20, zmm20, zmm19
    vaddps zmm20, zmm30, zmm20
    vsubps zmm11, zmm11, zmm28
    vmulps zmm19, zmm11, zmm19
    vaddps zmm19, zmm28, zmm19
    vsubps zmm19, zmm19, zmm20
    vmulps zmm17, zmm19, zmm17
    vaddps zmm17, zmm20, zmm17
    vsubps zmm17, zmm17, zmm8
    vmulps zmm16, zmm17, zmm16
    vaddps zmm16, zmm8, zmm16
    vmulps zmm16, zmm16, zmm15
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_general_G181]
    vmulps zmm17, zmm8, zmm27
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_general_G182]
    vmulps zmm19, zmm20, zmm16
    vaddps zmm19, zmm17, zmm19
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_general_G85]
    vaddps zmm19, zmm19, zmm17
    vmovups zmm28, [r8+384]
    vsubps zmm11, zmm9, zmm28
    vsubps zmm19, zmm11, zmm19
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_general_G194]
    vsubps zmm19, zmm19, zmm11
    vbroadcastss zmm30, DWORD PTR [rip+.Lskyasm2_general_G195]
    vmulps zmm19, zmm19, zmm30
    vmaxps zmm19, zmm19, zmm10
    vbroadcastss zmm18, DWORD PTR [rip+.Lskyasm2_general_G22]
    vminps zmm19, zmm19, zmm18
    vmulps zmm7, zmm19, zmm19
    vmulps zmm19, zmm31, zmm19
    vsubps zmm19, zmm23, zmm19
    vmulps zmm19, zmm7, zmm19
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_general_G196]
    vmulps zmm27, zmm7, zmm27
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_general_G197]
    vaddps zmm27, zmm13, zmm27
    vbroadcastss zmm25, DWORD PTR [rip+.Lskyasm2_general_G198]
    vmulps zmm16, zmm25, zmm16
    vaddps zmm16, zmm27, zmm16
    vmulps zmm16, zmm19, zmm16
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_general_G199]
    vsubps zmm9, zmm9, zmm19
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_general_G200]
    vmulps zmm9, zmm9, zmm27
    vmaxps zmm9, zmm9, zmm10
    vminps zmm9, zmm9, zmm18
    vmulps zmm27, zmm9, zmm9
    vmulps zmm9, zmm31, zmm9
    vsubps zmm9, zmm23, zmm9
    vmulps zmm9, zmm27, zmm9
    vaddps zmm9, zmm16, zmm9
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_general_G123]
    vmulps zmm27, zmm0, zmm16
    vmulps zmm3, zmm3, zmm16
    vmulps zmm16, zmm5, zmm16
    vaddps zmm27, zmm6, zmm27
    vmovups zmm6, [r8+1664]
    vaddps zmm3, zmm6, zmm3
    vmovups zmm6, [r8+1728]
    vaddps zmm16, zmm6, zmm16
    vmulps zmm6, zmm27, zmm27
    vmovaps [r8+.Lskyasm2_general_Gspill+0], zmm9
    vmulps zmm9, zmm3, zmm3
    vaddps zmm9, zmm6, zmm9
    vmulps zmm6, zmm16, zmm16
    vaddps zmm6, zmm9, zmm6
    vmaxps zmm6, zmm6, zmm10
    vsqrtps zmm6, zmm6
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_general_G4]
    vsubps zmm6, zmm6, zmm9
    vbroadcastss zmm9, DWORD PTR [rcx+60]
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G173]
    vmulps zmm9, zmm9, zmm5
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G174]
    vmulps zmm5, zmm6, zmm5
    vaddps zmm5, zmm9, zmm5
    vmovups zmm9, [r8+192]
    vmulps zmm9, zmm9, zmm5
    vmovups zmm0, [r8+256]
    vmulps zmm0, zmm0, zmm5
    vmovups zmm19, [r8+320]
    vmulps zmm5, zmm19, zmm5
    vaddps zmm9, zmm27, zmm9
    vaddps zmm0, zmm3, zmm0
    vaddps zmm5, zmm16, zmm5
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_general_G175]
    vmulps zmm9, zmm9, zmm16
    vmulps zmm0, zmm0, zmm16
    vmulps zmm5, zmm5, zmm16
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_general_G176]
    vaddps zmm27, zmm9, zmm3
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_general_G177]
    vaddps zmm3, zmm0, zmm3
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_general_G178]
    vaddps zmm16, zmm5, zmm16
    vrndscaleps zmm19, zmm27, 1
    vrndscaleps zmm25, zmm3, 1
    vrndscaleps zmm13, zmm16, 1
    vcvttps2dq zmm7, zmm19
    vcvttps2dq zmm18, zmm25
    vcvttps2dq zmm10, zmm13
    vsubps zmm19, zmm27, zmm19
    vmulps zmm27, zmm19, zmm19
    vmulps zmm19, zmm31, zmm19
    vsubps zmm19, zmm23, zmm19
    vmulps zmm19, zmm27, zmm19
    vsubps zmm25, zmm3, zmm25
    vmulps zmm3, zmm25, zmm25
    vmulps zmm25, zmm31, zmm25
    vsubps zmm25, zmm23, zmm25
    vmulps zmm25, zmm3, zmm25
    vsubps zmm13, zmm16, zmm13
    vmulps zmm16, zmm13, zmm13
    vmulps zmm13, zmm31, zmm13
    vsubps zmm13, zmm23, zmm13
    vmulps zmm13, zmm16, zmm13
    vpmulld zmm7, zmm7, zmm24
    vpmulld zmm18, zmm18, zmm22
    vpmulld zmm10, zmm10, zmm2
    vpaddd zmm7, zmm7, zmm21
    vpaddd zmm10, zmm18, zmm10
    vpaddd zmm10, zmm7, zmm10
    vpaddd zmm7, zmm10, zmm24
    vpaddd zmm18, zmm10, zmm22
    vpaddd zmm16, zmm10, zmm4
    vpsrld zmm3, zmm10, 15
    vpsrld zmm27, zmm7, 15
    vpsrld zmm30, zmm18, 15
    vpsrld zmm11, zmm16, 15
    vpxord zmm3, zmm10, zmm3
    vpxord zmm27, zmm7, zmm27
    vpxord zmm30, zmm18, zmm30
    vpxord zmm11, zmm16, zmm11
    vpmulld zmm3, zmm3, zmm1
    vpmulld zmm27, zmm27, zmm1
    vpmulld zmm30, zmm30, zmm1
    vpmulld zmm11, zmm11, zmm1
    vcvtdq2ps zmm3, zmm3
    vcvtdq2ps zmm27, zmm27
    vcvtdq2ps zmm30, zmm30
    vcvtdq2ps zmm11, zmm11
    vsubps zmm27, zmm27, zmm3
    vmulps zmm27, zmm27, zmm19
    vaddps zmm27, zmm3, zmm27
    vsubps zmm11, zmm11, zmm30
    vmulps zmm11, zmm11, zmm19
    vaddps zmm11, zmm30, zmm11
    vsubps zmm11, zmm11, zmm27
    vmulps zmm11, zmm11, zmm25
    vaddps zmm11, zmm27, zmm11
    vpaddd zmm27, zmm10, zmm2
    vpaddd zmm30, zmm10, zmm14
    vpaddd zmm3, zmm10, zmm29
    vpaddd zmm10, zmm10, zmm12
    vpsrld zmm16, zmm27, 15
    vpsrld zmm18, zmm30, 15
    vpsrld zmm7, zmm3, 15
    vpsrld zmm28, zmm10, 15
    vpxord zmm16, zmm27, zmm16
    vpxord zmm18, zmm30, zmm18
    vpxord zmm7, zmm3, zmm7
    vpxord zmm28, zmm10, zmm28
    vpmulld zmm16, zmm16, zmm1
    vpmulld zmm18, zmm18, zmm1
    vpmulld zmm7, zmm7, zmm1
    vpmulld zmm28, zmm28, zmm1
    vcvtdq2ps zmm16, zmm16
    vcvtdq2ps zmm18, zmm18
    vcvtdq2ps zmm7, zmm7
    vcvtdq2ps zmm28, zmm28
    vsubps zmm18, zmm18, zmm16
    vmulps zmm18, zmm18, zmm19
    vaddps zmm18, zmm16, zmm18
    vsubps zmm28, zmm28, zmm7
    vmulps zmm19, zmm28, zmm19
    vaddps zmm19, zmm7, zmm19
    vsubps zmm19, zmm19, zmm18
    vmulps zmm25, zmm19, zmm25
    vaddps zmm25, zmm18, zmm25
    vsubps zmm25, zmm25, zmm11
    vmulps zmm13, zmm25, zmm13
    vaddps zmm13, zmm11, zmm13
    vmulps zmm13, zmm13, zmm15
    vmulps zmm5, zmm5, zmm26
    vmulps zmm9, zmm9, zmm26
    vmulps zmm0, zmm0, zmm26
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_general_G80]
    vmulps zmm25, zmm13, zmm11
    vbroadcastss zmm18, DWORD PTR [rip+.Lskyasm2_general_G127]
    vmulps zmm19, zmm13, zmm18
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_general_G180]
    vmulps zmm28, zmm13, zmm7
    vaddps zmm25, zmm5, zmm25
    vaddps zmm19, zmm9, zmm19
    vaddps zmm28, zmm0, zmm28
    vrndscaleps zmm0, zmm25, 1
    vrndscaleps zmm9, zmm19, 1
    vrndscaleps zmm5, zmm28, 1
    vcvttps2dq zmm16, zmm0
    vcvttps2dq zmm10, zmm9
    vcvttps2dq zmm3, zmm5
    vsubps zmm0, zmm25, zmm0
    vmulps zmm25, zmm0, zmm0
    vmulps zmm0, zmm31, zmm0
    vsubps zmm0, zmm23, zmm0
    vmulps zmm0, zmm25, zmm0
    vsubps zmm9, zmm19, zmm9
    vmulps zmm19, zmm9, zmm9
    vmulps zmm9, zmm31, zmm9
    vsubps zmm9, zmm23, zmm9
    vmulps zmm9, zmm19, zmm9
    vsubps zmm5, zmm28, zmm5
    vmulps zmm28, zmm5, zmm5
    vmulps zmm5, zmm31, zmm5
    vsubps zmm5, zmm23, zmm5
    vmulps zmm5, zmm28, zmm5
    vpmulld zmm16, zmm16, zmm24
    vpmulld zmm10, zmm10, zmm22
    vpmulld zmm3, zmm3, zmm2
    vpaddd zmm16, zmm16, zmm21
    vpaddd zmm3, zmm10, zmm3
    vpaddd zmm3, zmm16, zmm3
    vpaddd zmm16, zmm3, zmm24
    vpaddd zmm10, zmm3, zmm22
    vpaddd zmm28, zmm3, zmm4
    vpsrld zmm19, zmm3, 15
    vpsrld zmm25, zmm16, 15
    vpsrld zmm30, zmm10, 15
    vpsrld zmm27, zmm28, 15
    vpxord zmm19, zmm3, zmm19
    vpxord zmm25, zmm16, zmm25
    vpxord zmm30, zmm10, zmm30
    vpxord zmm27, zmm28, zmm27
    vpmulld zmm19, zmm19, zmm1
    vpmulld zmm25, zmm25, zmm1
    vpmulld zmm30, zmm30, zmm1
    vpmulld zmm27, zmm27, zmm1
    vcvtdq2ps zmm19, zmm19
    vcvtdq2ps zmm25, zmm25
    vcvtdq2ps zmm30, zmm30
    vcvtdq2ps zmm27, zmm27
    vsubps zmm25, zmm25, zmm19
    vmulps zmm25, zmm25, zmm0
    vaddps zmm25, zmm19, zmm25
    vsubps zmm27, zmm27, zmm30
    vmulps zmm27, zmm27, zmm0
    vaddps zmm27, zmm30, zmm27
    vsubps zmm27, zmm27, zmm25
    vmulps zmm27, zmm27, zmm9
    vaddps zmm27, zmm25, zmm27
    vpaddd zmm25, zmm3, zmm2
    vpaddd zmm30, zmm3, zmm14
    vpaddd zmm19, zmm3, zmm29
    vpaddd zmm3, zmm3, zmm12
    vpsrld zmm28, zmm25, 15
    vpsrld zmm10, zmm30, 15
    vpsrld zmm16, zmm19, 15
    vpsrld zmm7, zmm3, 15
    vpxord zmm28, zmm25, zmm28
    vpxord zmm10, zmm30, zmm10
    vpxord zmm16, zmm19, zmm16
    vpxord zmm7, zmm3, zmm7
    vpmulld zmm28, zmm28, zmm1
    vpmulld zmm10, zmm10, zmm1
    vpmulld zmm16, zmm16, zmm1
    vpmulld zmm7, zmm7, zmm1
    vcvtdq2ps zmm28, zmm28
    vcvtdq2ps zmm10, zmm10
    vcvtdq2ps zmm16, zmm16
    vcvtdq2ps zmm7, zmm7
    vsubps zmm10, zmm10, zmm28
    vmulps zmm10, zmm10, zmm0
    vaddps zmm10, zmm28, zmm10
    vsubps zmm7, zmm7, zmm16
    vmulps zmm0, zmm7, zmm0
    vaddps zmm0, zmm16, zmm0
    vsubps zmm0, zmm0, zmm10
    vmulps zmm9, zmm0, zmm9
    vaddps zmm9, zmm10, zmm9
    vsubps zmm9, zmm9, zmm27
    vmulps zmm5, zmm9, zmm5
    vaddps zmm5, zmm27, zmm5
    vmulps zmm5, zmm5, zmm15
    vmulps zmm27, zmm8, zmm13
    vmulps zmm9, zmm20, zmm5
    vaddps zmm9, zmm27, zmm9
    vaddps zmm9, zmm9, zmm17
    vmovups zmm27, [r8+384]
    vsubps zmm10, zmm6, zmm27
    vsubps zmm9, zmm10, zmm9
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G194]
    vsubps zmm9, zmm9, zmm10
    vbroadcastss zmm0, DWORD PTR [rip+.Lskyasm2_general_G195]
    vmulps zmm9, zmm9, zmm0
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_general_G18]
    vmaxps zmm9, zmm9, zmm16
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_general_G22]
    vminps zmm9, zmm9, zmm7
    vmulps zmm28, zmm9, zmm9
    vmulps zmm9, zmm31, zmm9
    vsubps zmm9, zmm23, zmm9
    vmulps zmm9, zmm28, zmm9
    vbroadcastss zmm28, DWORD PTR [rip+.Lskyasm2_general_G196]
    vmulps zmm13, zmm28, zmm13
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_general_G197]
    vaddps zmm13, zmm3, zmm13
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_general_G198]
    vmulps zmm5, zmm19, zmm5
    vaddps zmm5, zmm13, zmm5
    vmulps zmm5, zmm9, zmm5
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_general_G199]
    vsubps zmm6, zmm6, zmm9
    vbroadcastss zmm13, DWORD PTR [rip+.Lskyasm2_general_G200]
    vmulps zmm6, zmm6, zmm13
    vmaxps zmm6, zmm6, zmm16
    vminps zmm6, zmm6, zmm7
    vmulps zmm30, zmm6, zmm6
    vmulps zmm6, zmm31, zmm6
    vsubps zmm6, zmm23, zmm6
    vmulps zmm6, zmm30, zmm6
    vaddps zmm6, zmm5, zmm6
    vbroadcastss zmm5, DWORD PTR [rcx+24]
    vbroadcastss zmm30, DWORD PTR [rip+.Lskyasm2_general_G235]
    vmulps zmm5, zmm5, zmm30
    vbroadcastss zmm25, DWORD PTR [rcx+28]
    vmulps zmm25, zmm25, zmm30
    vbroadcastss zmm13, DWORD PTR [rcx+32]
    vmulps zmm30, zmm13, zmm30
    vmovups zmm13, [r8+1600]
    vaddps zmm5, zmm13, zmm5
    vmovups zmm13, [r8+1664]
    vaddps zmm25, zmm13, zmm25
    vmovups zmm13, [r8+1728]
    vaddps zmm30, zmm13, zmm30
    vmulps zmm13, zmm5, zmm5
    vmulps zmm9, zmm25, zmm25
    vaddps zmm9, zmm13, zmm9
    vmulps zmm13, zmm30, zmm30
    vaddps zmm13, zmm9, zmm13
    vmaxps zmm13, zmm13, zmm16
    vsqrtps zmm13, zmm13
    vsubps zmm13, zmm13, DWORD PTR [rip+.Lskyasm2_general_G4]{1to16}
    vbroadcastss zmm9, DWORD PTR [rcx+60]
    vmulps zmm9, zmm9, DWORD PTR [rip+.Lskyasm2_general_G173]{1to16}
    vbroadcastss zmm19, DWORD PTR [rip+.Lskyasm2_general_G174]
    vmulps zmm19, zmm13, zmm19
    vaddps zmm19, zmm9, zmm19
    vmovups zmm9, [r8+192]
    vmulps zmm9, zmm9, zmm19
    vmovups zmm3, [r8+256]
    vmulps zmm3, zmm3, zmm19
    vmovups zmm28, [r8+320]
    vmulps zmm19, zmm28, zmm19
    vaddps zmm9, zmm5, zmm9
    vaddps zmm3, zmm25, zmm3
    vaddps zmm19, zmm30, zmm19
    vbroadcastss zmm30, DWORD PTR [rip+.Lskyasm2_general_G175]
    vmulps zmm9, zmm9, zmm30
    vmulps zmm3, zmm3, zmm30
    vmulps zmm30, zmm19, zmm30
    vaddps zmm19, zmm9, DWORD PTR [rip+.Lskyasm2_general_G176]{1to16}
    vaddps zmm25, zmm3, DWORD PTR [rip+.Lskyasm2_general_G177]{1to16}
    vaddps zmm5, zmm30, DWORD PTR [rip+.Lskyasm2_general_G178]{1to16}
    vrndscaleps zmm28, zmm19, 1
    vrndscaleps zmm7, zmm25, 1
    vrndscaleps zmm16, zmm5, 1
    vcvttps2dq zmm0, zmm28
    vcvttps2dq zmm10, zmm7
    vcvttps2dq zmm27, zmm16
    vsubps zmm28, zmm19, zmm28
    vmulps zmm19, zmm28, zmm28
    vmulps zmm28, zmm31, zmm28
    vsubps zmm28, zmm23, zmm28
    vmulps zmm28, zmm19, zmm28
    vsubps zmm7, zmm25, zmm7
    vmulps zmm25, zmm7, zmm7
    vmulps zmm7, zmm31, zmm7
    vsubps zmm7, zmm23, zmm7
    vmulps zmm7, zmm25, zmm7
    vsubps zmm16, zmm5, zmm16
    vmulps zmm5, zmm16, zmm16
    vmulps zmm16, zmm31, zmm16
    vsubps zmm16, zmm23, zmm16
    vmulps zmm16, zmm5, zmm16
    vpmulld zmm0, zmm0, zmm24
    vpmulld zmm10, zmm10, zmm22
    vpmulld zmm27, zmm27, zmm2
    vpaddd zmm0, zmm0, zmm21
    vpaddd zmm27, zmm10, zmm27
    vpaddd zmm27, zmm0, zmm27
    vpaddd zmm0, zmm27, zmm24
    vpaddd zmm10, zmm27, zmm22
    vpaddd zmm5, zmm27, zmm4
    vpsrld zmm25, zmm27, 15
    vpsrld zmm19, zmm0, 15
    vpsrld zmm17, zmm10, 15
    vpsrld zmm20, zmm5, 15
    vpxord zmm25, zmm27, zmm25
    vpxord zmm19, zmm0, zmm19
    vpxord zmm17, zmm10, zmm17
    vpxord zmm20, zmm5, zmm20
    vpmulld zmm25, zmm25, zmm1
    vpmulld zmm19, zmm19, zmm1
    vpmulld zmm17, zmm17, zmm1
    vpmulld zmm20, zmm20, zmm1
    vcvtdq2ps zmm25, zmm25
    vcvtdq2ps zmm19, zmm19
    vcvtdq2ps zmm17, zmm17
    vcvtdq2ps zmm20, zmm20
    vsubps zmm19, zmm19, zmm25
    vmulps zmm19, zmm19, zmm28
    vaddps zmm19, zmm25, zmm19
    vsubps zmm20, zmm20, zmm17
    vmulps zmm20, zmm20, zmm28
    vaddps zmm20, zmm17, zmm20
    vsubps zmm20, zmm20, zmm19
    vmulps zmm20, zmm20, zmm7
    vaddps zmm20, zmm19, zmm20
    vpaddd zmm19, zmm27, zmm2
    vpaddd zmm17, zmm27, zmm14
    vpaddd zmm25, zmm27, zmm29
    vpaddd zmm27, zmm27, zmm12
    vpsrld zmm5, zmm19, 15
    vpsrld zmm10, zmm17, 15
    vpsrld zmm0, zmm25, 15
    vpsrld zmm8, zmm27, 15
    vpxord zmm5, zmm19, zmm5
    vpxord zmm10, zmm17, zmm10
    vpxord zmm0, zmm25, zmm0
    vpxord zmm8, zmm27, zmm8
    vpmulld zmm5, zmm5, zmm1
    vpmulld zmm10, zmm10, zmm1
    vpmulld zmm0, zmm0, zmm1
    vpmulld zmm8, zmm8, zmm1
    vcvtdq2ps zmm5, zmm5
    vcvtdq2ps zmm10, zmm10
    vcvtdq2ps zmm0, zmm0
    vcvtdq2ps zmm8, zmm8
    vsubps zmm10, zmm10, zmm5
    vmulps zmm10, zmm10, zmm28
    vaddps zmm10, zmm5, zmm10
    vsubps zmm8, zmm8, zmm0
    vmulps zmm28, zmm8, zmm28
    vaddps zmm28, zmm0, zmm28
    vsubps zmm28, zmm28, zmm10
    vmulps zmm7, zmm28, zmm7
    vaddps zmm7, zmm10, zmm7
    vsubps zmm7, zmm7, zmm20
    vmulps zmm16, zmm7, zmm16
    vaddps zmm16, zmm20, zmm16
    vmulps zmm16, zmm16, zmm15
    vmulps zmm30, zmm30, zmm26
    vmulps zmm9, zmm9, zmm26
    vmulps zmm26, zmm3, zmm26
    vmulps zmm11, zmm16, zmm11
    vmulps zmm18, zmm16, zmm18
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_general_G180]
    vmulps zmm20, zmm16, zmm3
    vaddps zmm11, zmm30, zmm11
    vaddps zmm18, zmm9, zmm18
    vaddps zmm20, zmm26, zmm20
    vrndscaleps zmm26, zmm11, 1
    vrndscaleps zmm9, zmm18, 1
    vrndscaleps zmm30, zmm20, 1
    vcvttps2dq zmm7, zmm26
    vcvttps2dq zmm10, zmm9
    vcvttps2dq zmm28, zmm30
    vsubps zmm26, zmm11, zmm26
    vmulps zmm11, zmm26, zmm26
    vmulps zmm26, zmm31, zmm26
    vsubps zmm26, zmm23, zmm26
    vmulps zmm26, zmm11, zmm26
    vsubps zmm9, zmm18, zmm9
    vmulps zmm18, zmm9, zmm9
    vmulps zmm9, zmm31, zmm9
    vsubps zmm9, zmm23, zmm9
    vmulps zmm9, zmm18, zmm9
    vsubps zmm30, zmm20, zmm30
    vmulps zmm20, zmm30, zmm30
    vmulps zmm30, zmm31, zmm30
    vsubps zmm30, zmm23, zmm30
    vmulps zmm30, zmm20, zmm30
    vpmulld zmm7, zmm7, zmm24
    vpmulld zmm10, zmm10, zmm22
    vpmulld zmm28, zmm28, zmm2
    vpaddd zmm21, zmm7, zmm21
    vpaddd zmm28, zmm10, zmm28
    vpaddd zmm28, zmm21, zmm28
    vpaddd zmm24, zmm28, zmm24
    vpaddd zmm22, zmm28, zmm22
    vpaddd zmm4, zmm28, zmm4
    vpsrld zmm21, zmm28, 15
    vpsrld zmm10, zmm24, 15
    vpsrld zmm7, zmm22, 15
    vpsrld zmm20, zmm4, 15
    vpxord zmm21, zmm28, zmm21
    vpxord zmm10, zmm24, zmm10
    vpxord zmm7, zmm22, zmm7
    vpxord zmm20, zmm4, zmm20
    vpmulld zmm21, zmm21, zmm1
    vpmulld zmm10, zmm10, zmm1
    vpmulld zmm7, zmm7, zmm1
    vpmulld zmm20, zmm20, zmm1
    vcvtdq2ps zmm21, zmm21
    vcvtdq2ps zmm10, zmm10
    vcvtdq2ps zmm7, zmm7
    vcvtdq2ps zmm20, zmm20
    vsubps zmm10, zmm10, zmm21
    vmulps zmm10, zmm10, zmm26
    vaddps zmm10, zmm21, zmm10
    vsubps zmm20, zmm20, zmm7
    vmulps zmm20, zmm20, zmm26
    vaddps zmm20, zmm7, zmm20
    vsubps zmm20, zmm20, zmm10
    vmulps zmm20, zmm20, zmm9
    vaddps zmm20, zmm10, zmm20
    vpaddd zmm2, zmm28, zmm2
    vpaddd zmm14, zmm28, zmm14
    vpaddd zmm29, zmm28, zmm29
    vpaddd zmm12, zmm28, zmm12
    vpsrld zmm28, zmm2, 15
    vpsrld zmm10, zmm14, 15
    vpsrld zmm7, zmm29, 15
    vpsrld zmm21, zmm12, 15
    vpxord zmm28, zmm2, zmm28
    vpxord zmm10, zmm14, zmm10
    vpxord zmm7, zmm29, zmm7
    vpxord zmm21, zmm12, zmm21
    vpmulld zmm28, zmm28, zmm1
    vpmulld zmm10, zmm10, zmm1
    vpmulld zmm7, zmm7, zmm1
    vpmulld zmm1, zmm21, zmm1
    vcvtdq2ps zmm28, zmm28
    vcvtdq2ps zmm10, zmm10
    vcvtdq2ps zmm7, zmm7
    vcvtdq2ps zmm1, zmm1
    vsubps zmm10, zmm10, zmm28
    vmulps zmm10, zmm10, zmm26
    vaddps zmm10, zmm28, zmm10
    vsubps zmm1, zmm1, zmm7
    vmulps zmm26, zmm1, zmm26
    vaddps zmm26, zmm7, zmm26
    vsubps zmm26, zmm26, zmm10
    vmulps zmm9, zmm26, zmm9
    vaddps zmm9, zmm10, zmm9
    vsubps zmm9, zmm9, zmm20
    vmulps zmm30, zmm9, zmm30
    vaddps zmm30, zmm20, zmm30
    vmulps zmm15, zmm30, zmm15
    vbroadcastss zmm30, DWORD PTR [rip+.Lskyasm2_general_G181]
    vmulps zmm30, zmm30, zmm16
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_general_G182]
    vmulps zmm20, zmm20, zmm15
    vaddps zmm20, zmm30, zmm20
    vaddps zmm20, zmm20, DWORD PTR [rip+.Lskyasm2_general_G85]{1to16}
    vsubps zmm30, zmm13, [r8+384]
    vsubps zmm20, zmm30, zmm20
    vsubps zmm20, zmm20, DWORD PTR [rip+.Lskyasm2_general_G194]{1to16}
    vmulps zmm20, zmm20, DWORD PTR [rip+.Lskyasm2_general_G195]{1to16}
    vbroadcastss zmm30, DWORD PTR [rip+.Lskyasm2_general_G18]
    vmaxps zmm20, zmm20, zmm30
    vbroadcastss zmm9, DWORD PTR [rip+.Lskyasm2_general_G22]
    vminps zmm20, zmm20, zmm9
    vmulps zmm10, zmm20, zmm20
    vmulps zmm20, zmm31, zmm20
    vsubps zmm20, zmm23, zmm20
    vmulps zmm20, zmm10, zmm20
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G196]
    vmulps zmm16, zmm10, zmm16
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G197]
    vaddps zmm16, zmm10, zmm16
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G198]
    vmulps zmm15, zmm10, zmm15
    vaddps zmm15, zmm16, zmm15
    vmulps zmm15, zmm20, zmm15
    vsubps zmm13, zmm13, DWORD PTR [rip+.Lskyasm2_general_G199]{1to16}
    vmulps zmm13, zmm13, DWORD PTR [rip+.Lskyasm2_general_G200]{1to16}
    vmaxps zmm13, zmm13, zmm30
    vminps zmm13, zmm13, zmm9
    vmulps zmm20, zmm13, zmm13
    vmulps zmm13, zmm31, zmm13
    vsubps zmm13, zmm23, zmm13
    vmulps zmm13, zmm20, zmm13
    vaddps zmm13, zmm15, zmm13
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G236]
    vmovaps zmm20, [r8+.Lskyasm2_general_Gspill+0]
    vmulps zmm15, zmm15, zmm20
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_general_G237]
    vmulps zmm16, zmm16, zmm6
    vaddps zmm16, zmm15, zmm16
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G238]
    vmulps zmm15, zmm15, zmm13
    vaddps zmm15, zmm16, zmm15
    vmaxps zmm15, zmm15, zmm30
    vbroadcastss zmm16, DWORD PTR [rip+.Lskyasm2_general_G217]
    vmulps zmm26, zmm15, zmm16
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_general_G74]
    vaddps zmm26, zmm7, zmm26
    vmulps zmm26, zmm15, zmm26
    vaddps zmm26, zmm9, zmm26
    vmulps zmm26, zmm15, zmm26
    vaddps zmm26, zmm9, zmm26
    vdivps zmm26, zmm9, zmm26
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G239]
    vmulps zmm20, zmm15, zmm20
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G78]
    vmulps zmm6, zmm15, zmm6
    vaddps zmm6, zmm20, zmm6
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_general_G240]
    vmulps zmm13, zmm20, zmm13
    vaddps zmm13, zmm6, zmm13
    vmaxps zmm13, zmm13, zmm30
    vmulps zmm6, zmm13, zmm16
    vaddps zmm6, zmm7, zmm6
    vmulps zmm6, zmm13, zmm6
    vaddps zmm6, zmm9, zmm6
    vmulps zmm6, zmm13, zmm6
    vaddps zmm6, zmm9, zmm6
    vdivps zmm6, zmm9, zmm6
    /* Direct, diffuse and deep light, including ring eclipse. */
    vmovups zmm13, [r8+1856]
    vsubps zmm20, zmm13, DWORD PTR [rip+.Lskyasm2_general_G241]{1to16}
    vmulps zmm20, zmm20, DWORD PTR [rip+.Lskyasm2_general_G242]{1to16}
    vmaxps zmm20, zmm20, zmm30
    vminps zmm20, zmm20, zmm9
    vmulps zmm1, zmm20, zmm20
    vmulps zmm20, zmm31, zmm20
    vsubps zmm20, zmm23, zmm20
    vmulps zmm20, zmm1, zmm20
    vmovups zmm1, [r8+1792]
    vsubps zmm28, zmm1, DWORD PTR [rip+.Lskyasm2_general_G121]{1to16}
    vmulps zmm28, zmm28, DWORD PTR [rip+.Lskyasm2_general_G243]{1to16}
    vmaxps zmm28, zmm28, zmm30
    vminps zmm28, zmm28, zmm9
    vmulps zmm21, zmm28, zmm28
    vmulps zmm28, zmm31, zmm28
    vsubps zmm28, zmm23, zmm28
    vmulps zmm28, zmm21, zmm28
    vsubps zmm21, zmm13, DWORD PTR [rip+.Lskyasm2_general_G244]{1to16}
    vmulps zmm21, zmm21, DWORD PTR [rip+.Lskyasm2_general_G245]{1to16}
    vmaxps zmm21, zmm21, zmm30
    vminps zmm21, zmm21, zmm9
    vmulps zmm12, zmm21, zmm21
    vmulps zmm21, zmm31, zmm21
    vsubps zmm21, zmm23, zmm21
    vmulps zmm21, zmm12, zmm21
    vsubps zmm12, zmm13, DWORD PTR [rip+.Lskyasm2_general_G246]{1to16}
    vmulps zmm12, zmm12, DWORD PTR [rip+.Lskyasm2_general_G247]{1to16}
    vmaxps zmm12, zmm12, zmm30
    vminps zmm12, zmm12, zmm9
    vmulps zmm29, zmm12, zmm12
    vmulps zmm12, zmm31, zmm12
    vsubps zmm12, zmm23, zmm12
    vmulps zmm12, zmm29, zmm12
    vsubps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_general_G208]{1to16}
    vmulps zmm1, zmm1, DWORD PTR [rip+.Lskyasm2_general_G248]{1to16}
    vmaxps zmm1, zmm1, zmm30
    vminps zmm1, zmm1, zmm9
    vmulps zmm29, zmm1, zmm1
    vmulps zmm1, zmm31, zmm1
    vsubps zmm1, zmm23, zmm1
    vmulps zmm1, zmm29, zmm1
    vmovups zmm29, [r8+2816]
    vsubps zmm29, zmm29, DWORD PTR [rip+.Lskyasm2_general_G249]{1to16}
    vmulps zmm29, zmm29, DWORD PTR [rip+.Lskyasm2_general_G250]{1to16}
    vmaxps zmm29, zmm29, zmm30
    vminps zmm29, zmm29, zmm9
    vmulps zmm14, zmm29, zmm29
    vmulps zmm29, zmm31, zmm29
    vsubps zmm29, zmm23, zmm29
    vmulps zmm29, zmm14, zmm29
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_general_G251]
    vmovups zmm23, [r8+960]
    vsubps zmm14, zmm14, zmm23
    vbroadcastss zmm31, DWORD PTR [rip+.Lskyasm2_general_G252]
    vdivps zmm14, zmm31, zmm14
    vmulps zmm23, zmm23, zmm23
    vbroadcastss zmm31, DWORD PTR [rip+.Lskyasm2_general_G253]
    vmulps zmm23, zmm31, zmm23
    vaddps zmm23, zmm14, zmm23
    vmaxps zmm13, zmm13, zmm30
    vminps zmm13, zmm13, zmm9
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_general_G254]
    vmulps zmm13, zmm14, zmm13
    vbroadcastss zmm14, DWORD PTR [rip+.Lskyasm2_general_G9]
    vaddps zmm13, zmm14, zmm13
    vbroadcastss zmm31, DWORD PTR [rip+.Lskyasm2_general_G261]
    vmulps zmm31, zmm31, zmm12
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_general_G262]
    vmulps zmm2, zmm2, zmm12
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_general_G263]
    vmulps zmm12, zmm4, zmm12
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_general_G255]
    vaddps zmm31, zmm4, zmm31
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_general_G256]
    vaddps zmm2, zmm4, zmm2
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_general_G257]
    vaddps zmm12, zmm4, zmm12
    vbroadcastss zmm4, DWORD PTR [rip+.Lskyasm2_general_G264]
    vmovups zmm22, [r8+704]
    vsubps zmm4, zmm4, zmm22
    vbroadcastss zmm24, DWORD PTR [rip+.Lskyasm2_general_G265]
    vmovups zmm18, [r8+768]
    vsubps zmm24, zmm24, zmm18
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_general_G266]
    vmovups zmm0, [r8+832]
    vsubps zmm11, zmm11, zmm0
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_general_G267]
    vmulps zmm4, zmm4, zmm8
    vmulps zmm24, zmm24, zmm8
    vmulps zmm8, zmm11, zmm8
    vaddps zmm4, zmm22, zmm4
    vaddps zmm24, zmm18, zmm24
    vaddps zmm8, zmm0, zmm8
    vbroadcastss zmm0, DWORD PTR [rip+.Lskyasm2_general_G268]
    vmovups zmm18, [r8+2944]
    vmulps zmm0, zmm0, zmm18
    vbroadcastss zmm22, DWORD PTR [rip+.Lskyasm2_general_G269]
    vaddps zmm0, zmm22, zmm0
    vmulps zmm4, zmm4, zmm0
    vmulps zmm24, zmm24, zmm0
    vmulps zmm0, zmm8, zmm0
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_general_G273]
    vmulps zmm8, zmm8, zmm18
    vaddps zmm8, zmm10, zmm8
    vmulps zmm8, zmm1, zmm8
    vbroadcastss zmm10, DWORD PTR [rip+.Lskyasm2_general_G270]
    vsubps zmm10, zmm10, zmm4
    vbroadcastss zmm22, DWORD PTR [rip+.Lskyasm2_general_G271]
    vsubps zmm22, zmm22, zmm24
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_general_G272]
    vsubps zmm11, zmm11, zmm0
    vmulps zmm10, zmm10, zmm8
    vmulps zmm22, zmm22, zmm8
    vmulps zmm8, zmm11, zmm8
    vaddps zmm10, zmm4, zmm10
    vaddps zmm22, zmm24, zmm22
    vaddps zmm8, zmm0, zmm8
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_general_G279]
    vmulps zmm11, zmm11, zmm1
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G280]
    vmulps zmm5, zmm5, zmm1
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_general_G281]
    vmulps zmm1, zmm27, zmm1
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_general_G274]
    vaddps zmm11, zmm27, zmm11
    vaddps zmm5, zmm15, zmm5
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G275]
    vaddps zmm1, zmm15, zmm1
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G282]
    vmulps zmm15, zmm15, zmm6
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_general_G283]
    vaddps zmm15, zmm27, zmm15
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_general_G284]
    vmulps zmm25, zmm27, zmm13
    vbroadcastss zmm17, DWORD PTR [rip+.Lskyasm2_general_G201]
    vaddps zmm25, zmm17, zmm25
    vmulps zmm25, zmm15, zmm25
    vmulps zmm23, zmm23, zmm26
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G285]
    vmulps zmm29, zmm15, zmm29
    vbroadcastss zmm15, DWORD PTR [rip+.Lskyasm2_general_G174]
    vaddps zmm29, zmm15, zmm29
    vmulps zmm29, zmm23, zmm29
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_general_G286]
    vmulps zmm26, zmm23, zmm26
    vbroadcastss zmm23, DWORD PTR [rip+.Lskyasm2_general_G287]
    vaddps zmm26, zmm23, zmm26
    vmulps zmm26, zmm13, zmm26
    vaddps zmm29, zmm26, zmm29
    vmulps zmm31, zmm31, zmm29
    vmulps zmm2, zmm2, zmm29
    vmulps zmm29, zmm12, zmm29
    vmulps zmm11, zmm11, zmm25
    vmulps zmm5, zmm5, zmm25
    vmulps zmm25, zmm1, zmm25
    vaddps zmm11, zmm31, zmm11
    vaddps zmm5, zmm2, zmm5
    vaddps zmm25, zmm29, zmm25
    vmulps zmm11, zmm10, zmm11
    vmulps zmm5, zmm22, zmm5
    vmulps zmm25, zmm8, zmm25
    vmulps zmm6, zmm27, zmm6
    vaddps zmm6, zmm3, zmm6
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_general_G288]
    vmulps zmm3, zmm3, zmm6
    vbroadcastss zmm27, DWORD PTR [rip+.Lskyasm2_general_G289]
    vmulps zmm27, zmm27, zmm6
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_general_G290]
    vmulps zmm6, zmm8, zmm6
    vaddps zmm3, zmm11, zmm3
    vaddps zmm27, zmm5, zmm27
    vaddps zmm6, zmm25, zmm6
    vmulps zmm3, zmm3, zmm20
    vmulps zmm27, zmm27, zmm20
    vmulps zmm20, zmm6, zmm20
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_general_G291]
    vmulps zmm6, zmm6, [rdi+512]
    vsubps zmm6, zmm9, zmm6
    vmulps zmm3, zmm3, zmm6
    vmulps zmm27, zmm27, zmm6
    vmulps zmm6, zmm20, zmm6
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_general_G298]
    vmulps zmm20, zmm20, [r8+640]
    vbroadcastss zmm25, DWORD PTR [rip+.Lskyasm2_general_G299]
    vmulps zmm25, zmm25, [r8+512]
    vaddps zmm25, zmm20, zmm25
    vbroadcastss zmm20, DWORD PTR [rip+.Lskyasm2_general_G278]
    vmulps zmm20, zmm20, zmm25
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G300]
    vmulps zmm5, zmm5, zmm25
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_general_G301]
    vmulps zmm25, zmm11, zmm25
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_general_G292]
    vaddps zmm20, zmm11, zmm20
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_general_G293]
    vaddps zmm5, zmm11, zmm5
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_general_G294]
    vaddps zmm25, zmm11, zmm25
    vbroadcastss zmm11, DWORD PTR [rip+.Lskyasm2_general_G302]
    vmulps zmm18, zmm11, zmm18
    vaddps zmm18, zmm14, zmm18
    vmulps zmm20, zmm20, zmm18
    vmulps zmm5, zmm5, zmm18
    vmulps zmm18, zmm25, zmm18
    vbroadcastss zmm25, DWORD PTR [rip+.Lskyasm2_general_G303]
    vmulps zmm21, zmm25, zmm21
    vbroadcastss zmm25, DWORD PTR [rip+.Lskyasm2_general_G130]
    vaddps zmm21, zmm25, zmm21
    vmulps zmm4, zmm4, zmm21
    vmulps zmm24, zmm24, zmm21
    vmulps zmm21, zmm0, zmm21
    vaddps zmm4, zmm3, zmm4
    vaddps zmm24, zmm27, zmm24
    vaddps zmm21, zmm6, zmm21
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_general_G304]
    vmulps zmm6, zmm6, zmm28
    vsubps zmm6, zmm9, zmm6
    vmulps zmm4, zmm4, zmm6
    vmulps zmm24, zmm24, zmm6
    vmulps zmm6, zmm21, zmm6
    vmulps zmm20, zmm20, zmm28
    vmulps zmm5, zmm5, zmm28
    vmulps zmm28, zmm18, zmm28
    vaddps zmm20, zmm4, zmm20
    vaddps zmm5, zmm24, zmm5
    vaddps zmm28, zmm6, zmm28
    vmovups zmm6, [r8+3008]
    vmulps zmm6, zmm6, [r8+2880]
    vmulps zmm6, zmm6, DWORD PTR [rip+.Lskyasm2_general_G305]{1to16}
    vmaxps zmm30, zmm6, zmm30
    vmulps zmm16, zmm30, zmm16
    vaddps zmm16, zmm7, zmm16
    vmulps zmm16, zmm30, zmm16
    vaddps zmm16, zmm9, zmm16
    vmulps zmm16, zmm30, zmm16
    vaddps zmm16, zmm9, zmm16
    vdivps zmm16, zmm9, zmm16
    vblendmps zmm16{k3}, zmm9, zmm16
    vsubps zmm9, zmm9, zmm16
    vmovups zmm30, [r8+1472]
    vmulps zmm9, zmm30, zmm9
    vmulps zmm20, zmm20, zmm9
    vmulps zmm5, zmm5, zmm9
    vmulps zmm28, zmm28, zmm9
    vmovups zmm7, [r8+1280]
    vaddps zmm20, zmm7, zmm20
    vmovups zmm7, [r8+1344]
    vaddps zmm5, zmm7, zmm5
    vmovups zmm7, [r8+1408]
    vaddps zmm28, zmm7, zmm28
    vmovaps [r8+1280], zmm20
    vmovaps [r8+1344], zmm5
    vmovaps [r8+1408], zmm28
    vmovups zmm28, [r8+1536]
    vaddps zmm9, zmm28, zmm9
    vmovaps [r8+1536], zmm9
    vmulps zmm16, zmm30, zmm16
    vmovaps [r8+1472], zmm16
.Lskyasm2_general_giant_next:
    vmovups zmm0, [r8+1088]
    vmovups zmm1, [r8+1216]
    vcmpps k4, zmm0, zmm1, 17
    vbroadcastss zmm2, DWORD PTR [rip+.Lskyasm2_general_G282]
    vcmpps k5, zmm2, [r8+1536], 17
    kandw k4, k4, k5
    kandw k4, k4, k2
    vblendmps zmm1{k4}, zmm1, zmm0
    vmovaps [r8+1216], zmm1
    vaddps zmm0, zmm0, [r8+3008]
    vmovaps [r8+1088], zmm0
    dec eax
    jnz .Lskyasm2_general_giant_march
.Lskyasm2_general_giant_finish:
    /* Residual limb haze, brightness shoulder and background transmission. */
    vmovups zmm0, [r8+1152]
    vsubps zmm0, zmm0, [r8+1088]
    vbroadcastss zmm1, DWORD PTR [rip+.Lskyasm2_general_G18]
    vmaxps zmm0, zmm1, zmm0
    vmulps zmm0, zmm0, DWORD PTR [rip+.Lskyasm2_general_G71]{1to16}
    vmaxps zmm0, zmm0, zmm1
    vmulps zmm2, zmm0, DWORD PTR [rip+.Lskyasm2_general_G217]{1to16}
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_general_G74]
    vaddps zmm2, zmm3, zmm2
    vmulps zmm2, zmm0, zmm2
    vbroadcastss zmm3, DWORD PTR [rip+.Lskyasm2_general_G22]
    vaddps zmm2, zmm3, zmm2
    vmulps zmm2, zmm0, zmm2
    vaddps zmm2, zmm3, zmm2
    vdivps zmm2, zmm3, zmm2
    vblendmps zmm2{k1}, zmm2, zmm1
    vbroadcastss zmm0, DWORD PTR [rip+.Lskyasm2_general_G311]
    vmovups zmm4, [r8+896]
    vmulps zmm0, zmm0, zmm4
    vbroadcastss zmm5, DWORD PTR [rip+.Lskyasm2_general_G312]
    vmulps zmm5, zmm5, zmm4
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_general_G159]
    vmulps zmm4, zmm6, zmm4
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_general_G306]
    vaddps zmm0, zmm6, zmm0
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_general_G98]
    vaddps zmm5, zmm6, zmm5
    vbroadcastss zmm6, DWORD PTR [rip+.Lskyasm2_general_G307]
    vaddps zmm4, zmm6, zmm4
    vsubps zmm2, zmm3, zmm2
    vmovups zmm6, [r8+1472]
    vmulps zmm2, zmm6, zmm2
    vmulps zmm0, zmm0, zmm2
    vmulps zmm5, zmm5, zmm2
    vmulps zmm4, zmm4, zmm2
    vmovups zmm6, [r8+1280]
    vaddps zmm0, zmm6, zmm0
    vmovups zmm6, [r8+1344]
    vaddps zmm5, zmm6, zmm5
    vmovups zmm6, [r8+1408]
    vaddps zmm4, zmm6, zmm4
    vmovups zmm6, [r8+1536]
    vaddps zmm2, zmm6, zmm2
    vmaxps zmm6, zmm5, zmm4
    vmaxps zmm6, zmm0, zmm6
    vbroadcastss zmm7, DWORD PTR [rip+.Lskyasm2_general_G313]
    vsubps zmm6, zmm6, zmm7
    vmaxps zmm6, zmm1, zmm6
    vbroadcastss zmm8, DWORD PTR [rip+.Lskyasm2_general_G314]
    vmulps zmm8, zmm8, zmm6
    vaddps zmm8, zmm3, zmm8
    vdivps zmm8, zmm6, zmm8
    vaddps zmm8, zmm7, zmm8
    vaddps zmm6, zmm7, zmm6
    vdivps zmm6, zmm8, zmm6
    vmulps zmm0, zmm0, zmm6
    vmulps zmm5, zmm5, zmm6
    vmulps zmm6, zmm4, zmm6
    vsubps zmm2, zmm3, zmm2
    vmaxps zmm1, zmm2, zmm1
    vminps zmm3, zmm1, zmm3
    vmovups zmm1, [rdi+256]
    vmulps zmm1, zmm1, zmm3
    vmovups zmm2, [rdi+320]
    vmulps zmm2, zmm2, zmm3
    vmovups zmm4, [rdi+384]
    vmulps zmm3, zmm4, zmm3
    vaddps zmm1, zmm0, zmm1
    vaddps zmm2, zmm5, zmm2
    vaddps zmm3, zmm6, zmm3
    vmovups [rsi+0], zmm1
    vmovups [rsi+64], zmm2
    vmovups [rsi+128], zmm3
    vmovups zmm3, [r8+1216]
    vmovups [rsi+192], zmm3
    jmp .Lskyasm2_general_giant_advance
.Lskyasm2_general_giant_miss:
    vmovups zmm0, [rdi+256]
    vmovups [rsi+0], zmm0
    vmovups zmm0, [rdi+320]
    vmovups [rsi+64], zmm0
    vmovups zmm0, [rdi+384]
    vmovups [rsi+128], zmm0
    vmovups zmm0, [rdi+448]
    vmovups [rsi+192], zmm0
.Lskyasm2_general_giant_advance:
    add rdi, 576
    add rsi, 256
    dec rdx
    jnz .Lskyasm2_general_giant_packet
    mov rsp, rbp
    pop rbp
    vzeroupper
.Lskyasm2_general_giant_done:
    ret
.size .Lskyasm2_general_giant16,.-.Lskyasm2_general_giant16
.section .rodata
.balign 64
.Lskyasm2_general_G0:
.long 0x42200000
.Lskyasm2_general_G1:
.long 0x3e22f983
.Lskyasm2_general_G2:
.long 0x3f000000
.Lskyasm2_general_G3:
.long 0x7fffffff
.Lskyasm2_general_G4:
.long 0x41800000
.Lskyasm2_general_G5:
.long 0x41000000
.Lskyasm2_general_G6:
.long 0x3e666666
.Lskyasm2_general_G7:
.long 0x3f466666
.Lskyasm2_general_G8:
.long 0x42ae0000
.Lskyasm2_general_G9:
.long 0x3ed1eb85
.Lskyasm2_general_G10:
.long 0x43030000
.Lskyasm2_general_G11:
.long 0x3ebd70a4
.Lskyasm2_general_G12:
.long 0x410ca8ca
.Lskyasm2_general_G13:
.long 0x416adcc5
.Lskyasm2_general_G14:
.long 0xbf034a46
.Lskyasm2_general_G15:
.long 0x3e85780e
.Lskyasm2_general_G16:
.long 0xbf516499
.Lskyasm2_general_G17:
.long 0x80000000
.Lskyasm2_general_G18:
.long 0x00000000
.Lskyasm2_general_G19:
.long 0x41100000
.Lskyasm2_general_G20:
.long 0x401ae148
.Lskyasm2_general_G21:
.long 0xbf41f07c
.Lskyasm2_general_G22:
.long 0x3f800000
.Lskyasm2_general_G23:
.long 0x40000000
.Lskyasm2_general_G24:
.long 0x40400000
.Lskyasm2_general_G25:
.long 0x3f8f5c29
.Lskyasm2_general_G26:
.long 0x3908509c
.Lskyasm2_general_G27:
.long 0x40af0a3d
.Lskyasm2_general_G28:
.long 0x3fc90fdb
.Lskyasm2_general_G29:
.long 0x3fe8f5c3
.Lskyasm2_general_G30:
.long 0x3f8b851f
.Lskyasm2_general_G31:
.long 0x3f90a3d7
.Lskyasm2_general_G32:
.long 0x370e9b39
.Lskyasm2_general_G33:
.long 0x3eb33333
.Lskyasm2_general_G34:
.long 0x3de8f5c3
.Lskyasm2_general_G35:
.long 0x3d8b851f
.Lskyasm2_general_G36:
.long 0xbe449d84
.Lskyasm2_general_G37:
.long 0xbeb69244
.Lskyasm2_general_G38:
.long 0xbf6a10db
.Lskyasm2_general_G39:
.long 0x3dc08312
.Lskyasm2_general_G40:
.long 0x3e4ccccd
.Lskyasm2_general_G41:
.long 0xc09d70a4
.Lskyasm2_general_G42:
.long 0xbeb9e0b7
.Lskyasm2_general_G43:
.long 0x3ee1028d
.Lskyasm2_general_G44:
.long 0xbf5255dd
.Lskyasm2_general_G45:
.long 0x3da7ef9e
.Lskyasm2_general_G46:
.long 0xc086b852
.Lskyasm2_general_G47:
.long 0x3f4429af
.Lskyasm2_general_G48:
.long 0x3e931f43
.Lskyasm2_general_G49:
.long 0x3f131f43
.Lskyasm2_general_G50:
.long 0x3e10624e
.Lskyasm2_general_G51:
.long 0xc04b851f
.Lskyasm2_general_G52:
.long 0x3e9f7590
.Lskyasm2_general_G53:
.long 0xbf040d5b
.Lskyasm2_general_G54:
.long 0x3f4c4ea1
.Lskyasm2_general_G55:
.long 0x3e353f7d
.Lskyasm2_general_G56:
.long 0x40a245a2
.Lskyasm2_general_G57:
.long 0x41300000
.Lskyasm2_general_G58:
.long 0x41400000
.Lskyasm2_general_G59:
.long 0x41500000
.Lskyasm2_general_G60:
.long 0x428e0000
.Lskyasm2_general_G61:
.long 0x1dde90c9
.Lskyasm2_general_G62:
.long 0x43c42e4d
.Lskyasm2_general_G63:
.long 0x668b6e2f
.Lskyasm2_general_G64:
.long 0x6412b95f
.Lskyasm2_general_G65:
.long 0x61a2bf16
.Lskyasm2_general_G66:
.long 0x27d4eb2d
.Lskyasm2_general_G67:
.long 0x8469fef8
.Lskyasm2_general_G68:
.long 0xaa4f9c7c
.Lskyasm2_general_G69:
.long 0xc82e2d45
.Lskyasm2_general_G70:
.long 0x30000000
.Lskyasm2_general_G71:
.long 0x3ec28f5c
.Lskyasm2_general_G72:
.long 0x3f1eb852
.Lskyasm2_general_G73:
.long 0x42b20000
.Lskyasm2_general_G74:
.long 0x3ef5c28f
.Lskyasm2_general_G75:
.long 0x3f70a3d7
.Lskyasm2_general_G76:
.long 0x3ff70a3d
.Lskyasm2_general_G77:
.long 0x42580000
.Lskyasm2_general_G78:
.long 0x3ea8f5c3
.Lskyasm2_general_G79:
.long 0x4009999a
.Lskyasm2_general_G80:
.long 0x3f266666
.Lskyasm2_general_G81:
.long 0x3f028f5c
.Lskyasm2_general_G82:
.long 0x3c902de0
.Lskyasm2_general_G83:
.long 0x3c06594b
.Lskyasm2_general_G84:
.long 0x3b83126f
.Lskyasm2_general_G85:
.long 0x3b4b295f
.Lskyasm2_general_G86:
.long 0x42180000
.Lskyasm2_general_G87:
.long 0x3eb851ec
.Lskyasm2_general_G88:
.long 0x428c0000
.Lskyasm2_general_G89:
.long 0x3e6147ae
.Lskyasm2_general_G90:
.long 0x43310000
.Lskyasm2_general_G91:
.long 0x3e0f5c29
.Lskyasm2_general_G92:
.long 0x43bc0000
.Lskyasm2_general_G93:
.long 0x3db020c5
.Lskyasm2_general_G94:
.long 0x3ec83127
.Lskyasm2_general_G95:
.long 0x3e47ae14
.Lskyasm2_general_G96:
.long 0x3d27ef9e
.Lskyasm2_general_G97:
.long 0x3cdd2f1b
.Lskyasm2_general_G98:
.long 0x3cac0831
.Lskyasm2_general_G99:
.long 0x3f870a3d
.Lskyasm2_general_G100:
.long 0xc0b2c560
.Lskyasm2_general_G101:
.long 0x3f8e147b
.Lskyasm2_general_G102:
.long 0x41166666
.Lskyasm2_general_G103:
.long 0x3f204189
.Lskyasm2_general_G104:
.long 0x40a5c28f
.Lskyasm2_general_G105:
.long 0x3f3ae148
.Lskyasm2_general_G106:
.long 0x3ee24dd3
.Lskyasm2_general_G107:
.long 0xc07906f9
.Lskyasm2_general_G108:
.long 0x420c0000
.Lskyasm2_general_G109:
.long 0x402ccccd
.Lskyasm2_general_G110:
.long 0xbea3d70a
.Lskyasm2_general_G111:
.long 0x3f845e3f
.Lskyasm2_general_G112:
.long 0x3eeb851f
.Lskyasm2_general_G113:
.long 0x3d6147ae
.Lskyasm2_general_G114:
.long 0x3e1374bc
.Lskyasm2_general_G115:
.long 0x3db645a1
.Lskyasm2_general_G116:
.long 0x3c54fdf4
.Lskyasm2_general_G117:
.long 0x3c1ba5e3
.Lskyasm2_general_G118:
.long 0x3c343958
.Lskyasm2_general_G119:
.long 0x3e2e147b
.Lskyasm2_general_G120:
.long 0x3d03126f
.Lskyasm2_general_G121:
.long 0x3d6d9168
.Lskyasm2_general_G122:
.long 0x3dc28f5c
.Lskyasm2_general_G123:
.long 0x3c8b4396
.Lskyasm2_general_G124:
.long 0x3c1374bc
.Lskyasm2_general_G125:
.long 0x3c03126f
.Lskyasm2_general_G126:
.long 0x3f59999a
.Lskyasm2_general_G127:
.long 0x3e428f5c
.Lskyasm2_general_G128:
.long 0x3e849ba6
.Lskyasm2_general_G129:
.long 0x3df9db23
.Lskyasm2_general_G130:
.long 0x3dbc6a7f
.Lskyasm2_general_G131:
.long 0x3f7645a2
.Lskyasm2_general_G132:
.long 0x3f343958
.Lskyasm2_general_G133:
.long 0x3ee76c8b
.Lskyasm2_general_G134:
.long 0x3f33f7cf
.Lskyasm2_general_G135:
.long 0x3f14fdf4
.Lskyasm2_general_G136:
.long 0x3eb851eb
.Lskyasm2_general_G137:
.long 0x3f933333
.Lskyasm2_general_G138:
.long 0x3f8a9fbe
.Lskyasm2_general_G139:
.long 0x3e189375
.Lskyasm2_general_G140:
.long 0x3fde9bd4
.Lskyasm2_general_G141:
.long 0x3f6147ae
.Lskyasm2_general_G142:
.long 0x3e3d70a4
.Lskyasm2_general_G143:
.long 0x3e828f5c
.Lskyasm2_general_G144:
.long 0x3eb4bc6a
.Lskyasm2_general_G145:
.long 0x3f07ae14
.Lskyasm2_general_G146:
.long 0x4011745c
.Lskyasm2_general_G147:
.long 0x3f35c28f
.Lskyasm2_general_G148:
.long 0x3f8df3b6
.Lskyasm2_general_G149:
.long 0x3f84dd2f
.Lskyasm2_general_G150:
.long 0x3f7126e9
.Lskyasm2_general_G151:
.long 0x3f08b439
.Lskyasm2_general_G152:
.long 0x3d978d50
.Lskyasm2_general_G153:
.long 0x3f9872b0
.Lskyasm2_general_G154:
.long 0x3f133333
.Lskyasm2_general_G155:
.long 0x3e8624dd
.Lskyasm2_general_G156:
.long 0x3e48b439
.Lskyasm2_general_G157:
.long 0x3f0c49ba
.Lskyasm2_general_G158:
.long 0x3e8f5c29
.Lskyasm2_general_G159:
.long 0x3e800000
.Lskyasm2_general_G160:
.long 0x3f283127
.Lskyasm2_general_G161:
.long 0x3ee7ef9d
.Lskyasm2_general_G162:
.long 0x3e408312
.Lskyasm2_general_G163:
.long 0x3e3f7cee
.Lskyasm2_general_G164:
.long 0x3db645a2
.Lskyasm2_general_G165:
.long 0x3db22d0e
.Lskyasm2_general_G166:
.long 0x3f570a3d
.Lskyasm2_general_G167:
.long 0x43837269
.Lskyasm2_general_G168:
.long 0x437c6593
.Lskyasm2_general_G169:
.long 0xbe158106
.Lskyasm2_general_G170:
.long 0x400956cd
.Lskyasm2_general_G171:
.long 0x3f820c4a
.Lskyasm2_general_G172:
.long 0x3796feb5
.Lskyasm2_general_G173:
.long 0x392bf76a
.Lskyasm2_general_G174:
.long 0x3e9eb852
.Lskyasm2_general_G175:
.long 0x4189eb85
.Lskyasm2_general_G176:
.long 0x424c0000
.Lskyasm2_general_G177:
.long 0x42aa0000
.Lskyasm2_general_G178:
.long 0x42000000
.Lskyasm2_general_G179:
.long 0x4029999a
.Lskyasm2_general_G180:
.long 0x3ef0a3d7
.Lskyasm2_general_G181:
.long 0x3cc49ba6
.Lskyasm2_general_G182:
.long 0x3c449ba6
.Lskyasm2_general_G183:
.long 0x3ca3d70a
.Lskyasm2_general_G184:
.long 0xc276e9e2
.Lskyasm2_general_G185:
.long 0x43090000
.Lskyasm2_general_G186:
.long 0x3ba0902e
.Lskyasm2_general_G187:
.long 0xc363ca5a
.Lskyasm2_general_G188:
.long 0x3bbac711
.Lskyasm2_general_G189:
.long 0x4033d70a
.Lskyasm2_general_G190:
.long 0x40f7020c
.Lskyasm2_general_G191:
.long 0x3b0ede55
.Lskyasm2_general_G192:
.long 0x3a92ccf7
.Lskyasm2_general_G193:
.long 0x3af9096c
.Lskyasm2_general_G194:
.long 0x3b7f9724
.Lskyasm2_general_G195:
.long 0xc24b0bb3
.Lskyasm2_general_G196:
.long 0x3e99999a
.Lskyasm2_general_G197:
.long 0x3f451eb8
.Lskyasm2_general_G198:
.long 0x3df5c28f
.Lskyasm2_general_G199:
.long 0xbc03126f
.Lskyasm2_general_G200:
.long 0xc189ee59
.Lskyasm2_general_G201:
.long 0x3ed70a3d
.Lskyasm2_general_G202:
.long 0x3efae148
.Lskyasm2_general_G203:
.long 0x38d1b717
.Lskyasm2_general_G204:
.long 0x3e23d70a
.Lskyasm2_general_G205:
.long 0x3b86594b
.Lskyasm2_general_G206:
.long 0x3b38cfc0
.Lskyasm2_general_G207:
.long 0x3f333333
.Lskyasm2_general_G208:
.long 0x3d5d2f1b
.Lskyasm2_general_G209:
.long 0x3e581062
.Lskyasm2_general_G210:
.long 0xc0c31f38
.Lskyasm2_general_G211:
.long 0x3f3851ec
.Lskyasm2_general_G212:
.long 0x3da5e354
.Lskyasm2_general_G213:
.long 0xc1286bca
.Lskyasm2_general_G214:
.long 0x409d1eb8
.Lskyasm2_general_G215:
.long 0x3e5b22d1
.Lskyasm2_general_G216:
.long 0xc1cd20d0
.Lskyasm2_general_G217:
.long 0x3e70a3d7
.Lskyasm2_general_G218:
.long 0x3d958106
.Lskyasm2_general_G219:
.long 0xc137e876
.Lskyasm2_general_G220:
.long 0xbe24dd2f
.Lskyasm2_general_G221:
.long 0x40147dec
.Lskyasm2_general_G222:
.long 0x3f428f5c
.Lskyasm2_general_G223:
.long 0x3ccccccd
.Lskyasm2_general_G224:
.long 0x3cf5c28f
.Lskyasm2_general_G225:
.long 0x3d79db23
.Lskyasm2_general_G226:
.long 0x3f5020c5
.Lskyasm2_general_G227:
.long 0x3f49ba5f
.Lskyasm2_general_G228:
.long 0x3ee66666
.Lskyasm2_general_G229:
.long 0x3e418937
.Lskyasm2_general_G230:
.long 0x3fab020c
.Lskyasm2_general_G231:
.long 0x3f5ced91
.Lskyasm2_general_G232:
.long 0x3edba5e3
.Lskyasm2_general_G233:
.long 0x3e000000
.Lskyasm2_general_G234:
.long 0x3f29374c
.Lskyasm2_general_G235:
.long 0x3d3020c5
.Lskyasm2_general_G236:
.long 0x3fcb851f
.Lskyasm2_general_G237:
.long 0x40370a3d
.Lskyasm2_general_G238:
.long 0x40c147ae
.Lskyasm2_general_G239:
.long 0x3e624dd3
.Lskyasm2_general_G240:
.long 0x3f051eb8
.Lskyasm2_general_G241:
.long 0xbde353f8
.Lskyasm2_general_G242:
.long 0x405eff1c
.Lskyasm2_general_G243:
.long 0xc13e79e8
.Lskyasm2_general_G244:
.long 0x3de56042
.Lskyasm2_general_G245:
.long 0xc0744658
.Lskyasm2_general_G246:
.long 0x3ec7ae14
.Lskyasm2_general_G247:
.long 0xc01cdcdd
.Lskyasm2_general_G248:
.long 0x41055556
.Lskyasm2_general_G249:
.long 0xbba3d70a
.Lskyasm2_general_G250:
.long 0x42fa0001
.Lskyasm2_general_G251:
.long 0x3f84bc6a
.Lskyasm2_general_G252:
.long 0x3ced9168
.Lskyasm2_general_G253:
.long 0x3d7df3b6
.Lskyasm2_general_G254:
.long 0x3f170a3d
.Lskyasm2_general_G255:
.long 0x3f81cac1
.Lskyasm2_general_G256:
.long 0x3f791687
.Lskyasm2_general_G257:
.long 0x3f64dd2f
.Lskyasm2_general_G258:
.long 0x3fbced91
.Lskyasm2_general_G259:
.long 0x3f116873
.Lskyasm2_general_G260:
.long 0x3e7ae148
.Lskyasm2_general_G261:
.long 0x3eec8b40
.Lskyasm2_general_G262:
.long 0xbecf5c28
.Lskyasm2_general_G263:
.long 0xbf2624dd
.Lskyasm2_general_G264:
.long 0x3f55c28f
.Lskyasm2_general_G265:
.long 0x3f18d4fe
.Lskyasm2_general_G266:
.long 0x3ee04189
.Lskyasm2_general_G267:
.long 0x3e3851ec
.Lskyasm2_general_G268:
.long 0x3e116873
.Lskyasm2_general_G269:
.long 0x3f828f5c
.Lskyasm2_general_G270:
.long 0x3f78d4fe
.Lskyasm2_general_G271:
.long 0x3f69374c
.Lskyasm2_general_G272:
.long 0x3f56c8b4
.Lskyasm2_general_G273:
.long 0x3e570a3d
.Lskyasm2_general_G274:
.long 0x3eac0831
.Lskyasm2_general_G275:
.long 0x3efbe76d
.Lskyasm2_general_G276:
.long 0x3f2e978d
.Lskyasm2_general_G277:
.long 0x3f2872b0
.Lskyasm2_general_G278:
.long 0x3f30624e
.Lskyasm2_general_G279:
.long 0x3eb126e9
.Lskyasm2_general_G280:
.long 0x3ea7ef9d
.Lskyasm2_general_G281:
.long 0x3e49ba5e
.Lskyasm2_general_G282:
.long 0x3ee147ae
.Lskyasm2_general_G283:
.long 0x3e958106
.Lskyasm2_general_G284:
.long 0x3f147ae1
.Lskyasm2_general_G285:
.long 0x3faf5c29
.Lskyasm2_general_G286:
.long 0x3f2f9db2
.Lskyasm2_general_G287:
.long 0x3e374bc7
.Lskyasm2_general_G288:
.long 0x3cbc6a7f
.Lskyasm2_general_G289:
.long 0x3d178d50
.Lskyasm2_general_G290:
.long 0x3d99999a
.Lskyasm2_general_G291:
.long 0x3f4a3d71
.Lskyasm2_general_G292:
.long 0x3de353f8
.Lskyasm2_general_G293:
.long 0x3d449ba6
.Lskyasm2_general_G294:
.long 0x3d9374bc
.Lskyasm2_general_G295:
.long 0x3f4ccccd
.Lskyasm2_general_G296:
.long 0x3e676c8b
.Lskyasm2_general_G297:
.long 0x3d8b4396
.Lskyasm2_general_G298:
.long 0x3f0ccccd
.Lskyasm2_general_G299:
.long 0x3eae147b
.Lskyasm2_general_G300:
.long 0x3e3645a2
.Lskyasm2_general_G301:
.long 0xbb831260
.Lskyasm2_general_G302:
.long 0x3ef8d4fe
.Lskyasm2_general_G303:
.long 0x3d2c0831
.Lskyasm2_general_G304:
.long 0x3f19999a
.Lskyasm2_general_G305:
.long 0x436c0000
.Lskyasm2_general_G306:
.long 0x3c83126f
.Lskyasm2_general_G307:
.long 0x3d3c6a7f
.Lskyasm2_general_G308:
.long 0x3f360419
.Lskyasm2_general_G309:
.long 0x3ee872b0
.Lskyasm2_general_G310:
.long 0x3e978d50
.Lskyasm2_general_G311:
.long 0x3f31eb86
.Lskyasm2_general_G312:
.long 0x3eddb22d
.Lskyasm2_general_G313:
.long 0x3f47ae14
.Lskyasm2_general_G314:
.long 0x40466666
.section .note.GNU-stack,"",@progbits

 .att_syntax prefix
 .popsection
)PSKY");
