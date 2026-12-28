// ============================================================
// src/61_montgomery_asm.h - x86-64 Montgomery inline assembly kernels
// ============================================================
#if defined(__x86_64__) && defined(__GNUC__)
#if GJ_WIN64_GNU_ASM
__asm__(
".text\n"
".intel_syntax noprefix\n"
".weak myriad_montmul16u\n"
"myriad_montmul16u:\n"
"push rbx\n"
"push rbp\n"
"push rdi\n"
"push rsi\n"
"push r12\n"
"push r13\n"
"push r14\n"
"push r15\n"
"sub rsp, 144\n"
"mov rbp, qword ptr [rsp+248]\n"
"mov r12, rcx\n"
"mov r13, rdx\n"
"mov r14, r8\n"
"mov r15, r9\n"
"xor eax, eax\n"
"mov rdi, rsp\n"
"mov ecx, 18\n"
"rep stosq\n"
"xor r8d, r8d\n"
".Lmyriad_m16_outer:\n"
"mov rdx, qword ptr [r14+r8*8]\n"
"xor eax, eax\n"
"xor r9d, r9d\n"
"mulx r11, rax, qword ptr [r15+0]\n"
"adox rax, r9\n"
"adcx rax, qword ptr [rsp+0]\n"
"mov qword ptr [rsp+0], rax\n"
"mulx r9, rax, qword ptr [r15+8]\n"
"adox rax, r11\n"
"adcx rax, qword ptr [rsp+8]\n"
"mov qword ptr [rsp+8], rax\n"
"mulx r11, rax, qword ptr [r15+16]\n"
"adox rax, r9\n"
"adcx rax, qword ptr [rsp+16]\n"
"mov qword ptr [rsp+16], rax\n"
"mulx r9, rax, qword ptr [r15+24]\n"
"adox rax, r11\n"
"adcx rax, qword ptr [rsp+24]\n"
"mov qword ptr [rsp+24], rax\n"
"mulx r11, rax, qword ptr [r15+32]\n"
"adox rax, r9\n"
"adcx rax, qword ptr [rsp+32]\n"
"mov qword ptr [rsp+32], rax\n"
"mulx r9, rax, qword ptr [r15+40]\n"
"adox rax, r11\n"
"adcx rax, qword ptr [rsp+40]\n"
"mov qword ptr [rsp+40], rax\n"
"mulx r11, rax, qword ptr [r15+48]\n"
"adox rax, r9\n"
"adcx rax, qword ptr [rsp+48]\n"
"mov qword ptr [rsp+48], rax\n"
"mulx r9, rax, qword ptr [r15+56]\n"
"adox rax, r11\n"
"adcx rax, qword ptr [rsp+56]\n"
"mov qword ptr [rsp+56], rax\n"
"mulx r11, rax, qword ptr [r15+64]\n"
"adox rax, r9\n"
"adcx rax, qword ptr [rsp+64]\n"
"mov qword ptr [rsp+64], rax\n"
"mulx r9, rax, qword ptr [r15+72]\n"
"adox rax, r11\n"
"adcx rax, qword ptr [rsp+72]\n"
"mov qword ptr [rsp+72], rax\n"
"mulx r11, rax, qword ptr [r15+80]\n"
"adox rax, r9\n"
"adcx rax, qword ptr [rsp+80]\n"
"mov qword ptr [rsp+80], rax\n"
"mulx r9, rax, qword ptr [r15+88]\n"
"adox rax, r11\n"
"adcx rax, qword ptr [rsp+88]\n"
"mov qword ptr [rsp+88], rax\n"
"mulx r11, rax, qword ptr [r15+96]\n"
"adox rax, r9\n"
"adcx rax, qword ptr [rsp+96]\n"
"mov qword ptr [rsp+96], rax\n"
"mulx r9, rax, qword ptr [r15+104]\n"
"adox rax, r11\n"
"adcx rax, qword ptr [rsp+104]\n"
"mov qword ptr [rsp+104], rax\n"
"mulx r11, rax, qword ptr [r15+112]\n"
"adox rax, r9\n"
"adcx rax, qword ptr [rsp+112]\n"
"mov qword ptr [rsp+112], rax\n"
"mulx r9, rax, qword ptr [r15+120]\n"
"adox rax, r11\n"
"adcx rax, qword ptr [rsp+120]\n"
"mov qword ptr [rsp+120], rax\n"
"mov rax, r9\n"
"mov edx, 0\n"
"adcx rax, rdx\n"
"adox rax, rdx\n"
"add qword ptr [rsp+128], rax\n"
"adc qword ptr [rsp+136], 0\n"
"mov rdx, qword ptr [rsp]\n"
"imul rdx, r13\n"
"xor eax, eax\n"
"xor r9d, r9d\n"
"mulx r11, rax, qword ptr [r12+0]\n"
"adox rax, r9\n"
"adcx rax, qword ptr [rsp+0]\n"
"mulx r9, rax, qword ptr [r12+8]\n"
"adox rax, r11\n"
"adcx rax, qword ptr [rsp+8]\n"
"mov qword ptr [rsp+0], rax\n"
"mulx r11, rax, qword ptr [r12+16]\n"
"adox rax, r9\n"
"adcx rax, qword ptr [rsp+16]\n"
"mov qword ptr [rsp+8], rax\n"
"mulx r9, rax, qword ptr [r12+24]\n"
"adox rax, r11\n"
"adcx rax, qword ptr [rsp+24]\n"
"mov qword ptr [rsp+16], rax\n"
"mulx r11, rax, qword ptr [r12+32]\n"
"adox rax, r9\n"
"adcx rax, qword ptr [rsp+32]\n"
"mov qword ptr [rsp+24], rax\n"
"mulx r9, rax, qword ptr [r12+40]\n"
"adox rax, r11\n"
"adcx rax, qword ptr [rsp+40]\n"
"mov qword ptr [rsp+32], rax\n"
"mulx r11, rax, qword ptr [r12+48]\n"
"adox rax, r9\n"
"adcx rax, qword ptr [rsp+48]\n"
"mov qword ptr [rsp+40], rax\n"
"mulx r9, rax, qword ptr [r12+56]\n"
"adox rax, r11\n"
"adcx rax, qword ptr [rsp+56]\n"
"mov qword ptr [rsp+48], rax\n"
"mulx r11, rax, qword ptr [r12+64]\n"
"adox rax, r9\n"
"adcx rax, qword ptr [rsp+64]\n"
"mov qword ptr [rsp+56], rax\n"
"mulx r9, rax, qword ptr [r12+72]\n"
"adox rax, r11\n"
"adcx rax, qword ptr [rsp+72]\n"
"mov qword ptr [rsp+64], rax\n"
"mulx r11, rax, qword ptr [r12+80]\n"
"adox rax, r9\n"
"adcx rax, qword ptr [rsp+80]\n"
"mov qword ptr [rsp+72], rax\n"
"mulx r9, rax, qword ptr [r12+88]\n"
"adox rax, r11\n"
"adcx rax, qword ptr [rsp+88]\n"
"mov qword ptr [rsp+80], rax\n"
"mulx r11, rax, qword ptr [r12+96]\n"
"adox rax, r9\n"
"adcx rax, qword ptr [rsp+96]\n"
"mov qword ptr [rsp+88], rax\n"
"mulx r9, rax, qword ptr [r12+104]\n"
"adox rax, r11\n"
"adcx rax, qword ptr [rsp+104]\n"
"mov qword ptr [rsp+96], rax\n"
"mulx r11, rax, qword ptr [r12+112]\n"
"adox rax, r9\n"
"adcx rax, qword ptr [rsp+112]\n"
"mov qword ptr [rsp+104], rax\n"
"mulx r9, rax, qword ptr [r12+120]\n"
"adox rax, r11\n"
"adcx rax, qword ptr [rsp+120]\n"
"mov qword ptr [rsp+112], rax\n"
"mov rax, r9\n"
"mov edx, 0\n"
"adcx rax, rdx\n"
"adox rax, rdx\n"
"mov rdx, qword ptr [rsp+128]\n"
"add rdx, rax\n"
"mov qword ptr [rsp+120], rdx\n"
"mov rdx, qword ptr [rsp+136]\n"
"adc rdx, 0\n"
"mov qword ptr [rsp+128], rdx\n"
"mov qword ptr [rsp+136], 0\n"
"inc r8\n"
"cmp r8, 16\n"
"jb .Lmyriad_m16_outer\n"
"mov rax, qword ptr [rsp+128]\n"
"test rax, rax\n"
"jne .Lmyriad_m16_sub\n"
"mov ecx, 15\n"
".Lmyriad_m16_cmp:\n"
"mov rax, qword ptr [rsp+rcx*8]\n"
"mov rdx, qword ptr [r12+rcx*8]\n"
"cmp rax, rdx\n"
"ja .Lmyriad_m16_sub\n"
"jb .Lmyriad_m16_done\n"
"dec ecx\n"
"jns .Lmyriad_m16_cmp\n"
".Lmyriad_m16_sub:\n"
"clc\n"
"mov ecx, 16\n"
"mov rdi, rsp\n"
"mov rsi, r12\n"
".Lmyriad_m16_subloop:\n"
"mov rax, qword ptr [rdi]\n"
"sbb rax, qword ptr [rsi]\n"
"mov qword ptr [rdi], rax\n"
"lea rdi, [rdi+8]\n"
"lea rsi, [rsi+8]\n"
"dec ecx\n"
"jnz .Lmyriad_m16_subloop\n"
".Lmyriad_m16_done:\n"
"xor ecx, ecx\n"
".Lmyriad_m16_copy:\n"
"mov rax, qword ptr [rsp+rcx*8]\n"
"mov qword ptr [rbp+rcx*8], rax\n"
"inc rcx\n"
"cmp rcx, 16\n"
"jb .Lmyriad_m16_copy\n"
"add rsp, 144\n"
"pop r15\n"
"pop r14\n"
"pop r13\n"
"pop r12\n"
"pop rsi\n"
"pop rdi\n"
"pop rbp\n"
"pop rbx\n"
"ret\n"
".att_syntax prefix\n");
#endif
extern "C" void myriad_montmul16u(const u64 *mod, u64 n0, const u64 *a, const u64 *b, u64 *out);
// MYRIAD_NT_MONT_ASM_BEGIN
#if GJ_WIN64_GNU_ASM
__asm__(R"XM(
.text
.intel_syntax noprefix
.p2align 4
.weak myriad_montmul4u
myriad_montmul4u:
push rbx
push rbp
push rdi
push rsi
push r12
push r13
push r14
push r15
sub rsp, 48
mov rbp, qword ptr [rsp+152]
mov r12, rcx
mov r13, rdx
mov r14, r8
mov r15, r9
xor eax, eax
mov rdi, rsp
mov ecx, 6
rep stosq
mov rdx, qword ptr [r14+0]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r15+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mov qword ptr [rsp+0], rax
mulx r9, rax, qword ptr [r15+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+8], rax
mulx r11, rax, qword ptr [r15+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+16], rax
mulx r9, rax, qword ptr [r15+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
add qword ptr [rsp+32], rax
adc qword ptr [rsp+40], 0
mov rdx, qword ptr [rsp]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+0], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+16], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
mov rdx, qword ptr [rsp+32]
add rdx, rax
mov qword ptr [rsp+24], rdx
mov rdx, qword ptr [rsp+40]
adc rdx, 0
mov qword ptr [rsp+32], rdx
mov qword ptr [rsp+40], 0
mov rdx, qword ptr [r14+8]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r15+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mov qword ptr [rsp+0], rax
mulx r9, rax, qword ptr [r15+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+8], rax
mulx r11, rax, qword ptr [r15+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+16], rax
mulx r9, rax, qword ptr [r15+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
add qword ptr [rsp+32], rax
adc qword ptr [rsp+40], 0
mov rdx, qword ptr [rsp]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+0], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+16], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
mov rdx, qword ptr [rsp+32]
add rdx, rax
mov qword ptr [rsp+24], rdx
mov rdx, qword ptr [rsp+40]
adc rdx, 0
mov qword ptr [rsp+32], rdx
mov qword ptr [rsp+40], 0
mov rdx, qword ptr [r14+16]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r15+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mov qword ptr [rsp+0], rax
mulx r9, rax, qword ptr [r15+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+8], rax
mulx r11, rax, qword ptr [r15+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+16], rax
mulx r9, rax, qword ptr [r15+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
add qword ptr [rsp+32], rax
adc qword ptr [rsp+40], 0
mov rdx, qword ptr [rsp]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+0], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+16], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
mov rdx, qword ptr [rsp+32]
add rdx, rax
mov qword ptr [rsp+24], rdx
mov rdx, qword ptr [rsp+40]
adc rdx, 0
mov qword ptr [rsp+32], rdx
mov qword ptr [rsp+40], 0
mov rdx, qword ptr [r14+24]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r15+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mov qword ptr [rsp+0], rax
mulx r9, rax, qword ptr [r15+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+8], rax
mulx r11, rax, qword ptr [r15+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+16], rax
mulx r9, rax, qword ptr [r15+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
add qword ptr [rsp+32], rax
adc qword ptr [rsp+40], 0
mov rdx, qword ptr [rsp]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+0], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+16], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
mov rdx, qword ptr [rsp+32]
add rdx, rax
mov qword ptr [rsp+24], rdx
mov rdx, qword ptr [rsp+40]
adc rdx, 0
mov qword ptr [rsp+32], rdx
mov qword ptr [rsp+40], 0
mov rax, qword ptr [rsp+32]
test rax, rax
jne .Lmyriad_m4_sub
mov ecx, 3
.Lmyriad_m4_cmp:
mov rax, qword ptr [rsp+rcx*8]
mov rdx, qword ptr [r12+rcx*8]
cmp rax, rdx
ja .Lmyriad_m4_sub
jb .Lmyriad_m4_done
dec ecx
jns .Lmyriad_m4_cmp
.Lmyriad_m4_sub:
clc
mov ecx, 4
mov rdi, rsp
mov rsi, r12
.Lmyriad_m4_subloop:
mov rax, qword ptr [rdi]
sbb rax, qword ptr [rsi]
mov qword ptr [rdi], rax
lea rdi, [rdi+8]
lea rsi, [rsi+8]
dec ecx
jnz .Lmyriad_m4_subloop
.Lmyriad_m4_done:
xor ecx, ecx
.Lmyriad_m4_copy:
mov rax, qword ptr [rsp+rcx*8]
mov qword ptr [rbp+rcx*8], rax
inc rcx
cmp rcx, 4
jb .Lmyriad_m4_copy
add rsp, 48
pop r15
pop r14
pop r13
pop r12
pop rsi
pop rdi
pop rbp
pop rbx
ret
.p2align 4
.weak myriad_montmul8u
myriad_montmul8u:
push rbx
push rbp
push rdi
push rsi
push r12
push r13
push r14
push r15
sub rsp, 80
mov rbp, qword ptr [rsp+184]
mov r12, rcx
mov r13, rdx
mov r14, r8
mov r15, r9
xor eax, eax
mov rdi, rsp
mov ecx, 10
rep stosq
mov rdx, qword ptr [r14+0]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r15+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mov qword ptr [rsp+0], rax
mulx r9, rax, qword ptr [r15+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+8], rax
mulx r11, rax, qword ptr [r15+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+16], rax
mulx r9, rax, qword ptr [r15+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mulx r11, rax, qword ptr [r15+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+32], rax
mulx r9, rax, qword ptr [r15+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r11, rax, qword ptr [r15+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r9, rax, qword ptr [r15+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
add qword ptr [rsp+64], rax
adc qword ptr [rsp+72], 0
mov rdx, qword ptr [rsp]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+0], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+16], rax
mulx r11, rax, qword ptr [r12+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r12+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+32], rax
mulx r11, rax, qword ptr [r12+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r12+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+48], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
mov rdx, qword ptr [rsp+64]
add rdx, rax
mov qword ptr [rsp+56], rdx
mov rdx, qword ptr [rsp+72]
adc rdx, 0
mov qword ptr [rsp+64], rdx
mov qword ptr [rsp+72], 0
mov rdx, qword ptr [r14+8]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r15+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mov qword ptr [rsp+0], rax
mulx r9, rax, qword ptr [r15+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+8], rax
mulx r11, rax, qword ptr [r15+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+16], rax
mulx r9, rax, qword ptr [r15+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mulx r11, rax, qword ptr [r15+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+32], rax
mulx r9, rax, qword ptr [r15+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r11, rax, qword ptr [r15+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r9, rax, qword ptr [r15+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
add qword ptr [rsp+64], rax
adc qword ptr [rsp+72], 0
mov rdx, qword ptr [rsp]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+0], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+16], rax
mulx r11, rax, qword ptr [r12+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r12+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+32], rax
mulx r11, rax, qword ptr [r12+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r12+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+48], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
mov rdx, qword ptr [rsp+64]
add rdx, rax
mov qword ptr [rsp+56], rdx
mov rdx, qword ptr [rsp+72]
adc rdx, 0
mov qword ptr [rsp+64], rdx
mov qword ptr [rsp+72], 0
mov rdx, qword ptr [r14+16]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r15+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mov qword ptr [rsp+0], rax
mulx r9, rax, qword ptr [r15+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+8], rax
mulx r11, rax, qword ptr [r15+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+16], rax
mulx r9, rax, qword ptr [r15+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mulx r11, rax, qword ptr [r15+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+32], rax
mulx r9, rax, qword ptr [r15+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r11, rax, qword ptr [r15+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r9, rax, qword ptr [r15+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
add qword ptr [rsp+64], rax
adc qword ptr [rsp+72], 0
mov rdx, qword ptr [rsp]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+0], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+16], rax
mulx r11, rax, qword ptr [r12+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r12+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+32], rax
mulx r11, rax, qword ptr [r12+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r12+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+48], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
mov rdx, qword ptr [rsp+64]
add rdx, rax
mov qword ptr [rsp+56], rdx
mov rdx, qword ptr [rsp+72]
adc rdx, 0
mov qword ptr [rsp+64], rdx
mov qword ptr [rsp+72], 0
mov rdx, qword ptr [r14+24]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r15+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mov qword ptr [rsp+0], rax
mulx r9, rax, qword ptr [r15+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+8], rax
mulx r11, rax, qword ptr [r15+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+16], rax
mulx r9, rax, qword ptr [r15+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mulx r11, rax, qword ptr [r15+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+32], rax
mulx r9, rax, qword ptr [r15+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r11, rax, qword ptr [r15+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r9, rax, qword ptr [r15+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
add qword ptr [rsp+64], rax
adc qword ptr [rsp+72], 0
mov rdx, qword ptr [rsp]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+0], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+16], rax
mulx r11, rax, qword ptr [r12+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r12+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+32], rax
mulx r11, rax, qword ptr [r12+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r12+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+48], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
mov rdx, qword ptr [rsp+64]
add rdx, rax
mov qword ptr [rsp+56], rdx
mov rdx, qword ptr [rsp+72]
adc rdx, 0
mov qword ptr [rsp+64], rdx
mov qword ptr [rsp+72], 0
mov rdx, qword ptr [r14+32]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r15+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mov qword ptr [rsp+0], rax
mulx r9, rax, qword ptr [r15+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+8], rax
mulx r11, rax, qword ptr [r15+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+16], rax
mulx r9, rax, qword ptr [r15+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mulx r11, rax, qword ptr [r15+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+32], rax
mulx r9, rax, qword ptr [r15+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r11, rax, qword ptr [r15+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r9, rax, qword ptr [r15+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
add qword ptr [rsp+64], rax
adc qword ptr [rsp+72], 0
mov rdx, qword ptr [rsp]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+0], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+16], rax
mulx r11, rax, qword ptr [r12+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r12+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+32], rax
mulx r11, rax, qword ptr [r12+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r12+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+48], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
mov rdx, qword ptr [rsp+64]
add rdx, rax
mov qword ptr [rsp+56], rdx
mov rdx, qword ptr [rsp+72]
adc rdx, 0
mov qword ptr [rsp+64], rdx
mov qword ptr [rsp+72], 0
mov rdx, qword ptr [r14+40]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r15+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mov qword ptr [rsp+0], rax
mulx r9, rax, qword ptr [r15+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+8], rax
mulx r11, rax, qword ptr [r15+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+16], rax
mulx r9, rax, qword ptr [r15+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mulx r11, rax, qword ptr [r15+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+32], rax
mulx r9, rax, qword ptr [r15+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r11, rax, qword ptr [r15+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r9, rax, qword ptr [r15+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
add qword ptr [rsp+64], rax
adc qword ptr [rsp+72], 0
mov rdx, qword ptr [rsp]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+0], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+16], rax
mulx r11, rax, qword ptr [r12+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r12+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+32], rax
mulx r11, rax, qword ptr [r12+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r12+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+48], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
mov rdx, qword ptr [rsp+64]
add rdx, rax
mov qword ptr [rsp+56], rdx
mov rdx, qword ptr [rsp+72]
adc rdx, 0
mov qword ptr [rsp+64], rdx
mov qword ptr [rsp+72], 0
mov rdx, qword ptr [r14+48]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r15+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mov qword ptr [rsp+0], rax
mulx r9, rax, qword ptr [r15+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+8], rax
mulx r11, rax, qword ptr [r15+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+16], rax
mulx r9, rax, qword ptr [r15+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mulx r11, rax, qword ptr [r15+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+32], rax
mulx r9, rax, qword ptr [r15+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r11, rax, qword ptr [r15+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r9, rax, qword ptr [r15+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
add qword ptr [rsp+64], rax
adc qword ptr [rsp+72], 0
mov rdx, qword ptr [rsp]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+0], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+16], rax
mulx r11, rax, qword ptr [r12+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r12+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+32], rax
mulx r11, rax, qword ptr [r12+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r12+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+48], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
mov rdx, qword ptr [rsp+64]
add rdx, rax
mov qword ptr [rsp+56], rdx
mov rdx, qword ptr [rsp+72]
adc rdx, 0
mov qword ptr [rsp+64], rdx
mov qword ptr [rsp+72], 0
mov rdx, qword ptr [r14+56]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r15+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mov qword ptr [rsp+0], rax
mulx r9, rax, qword ptr [r15+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+8], rax
mulx r11, rax, qword ptr [r15+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+16], rax
mulx r9, rax, qword ptr [r15+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mulx r11, rax, qword ptr [r15+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+32], rax
mulx r9, rax, qword ptr [r15+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r11, rax, qword ptr [r15+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r9, rax, qword ptr [r15+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
add qword ptr [rsp+64], rax
adc qword ptr [rsp+72], 0
mov rdx, qword ptr [rsp]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+0], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+16], rax
mulx r11, rax, qword ptr [r12+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r12+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+32], rax
mulx r11, rax, qword ptr [r12+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r12+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+48], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
mov rdx, qword ptr [rsp+64]
add rdx, rax
mov qword ptr [rsp+56], rdx
mov rdx, qword ptr [rsp+72]
adc rdx, 0
mov qword ptr [rsp+64], rdx
mov qword ptr [rsp+72], 0
mov rax, qword ptr [rsp+64]
test rax, rax
jne .Lmyriad_m8_sub
mov ecx, 7
.Lmyriad_m8_cmp:
mov rax, qword ptr [rsp+rcx*8]
mov rdx, qword ptr [r12+rcx*8]
cmp rax, rdx
ja .Lmyriad_m8_sub
jb .Lmyriad_m8_done
dec ecx
jns .Lmyriad_m8_cmp
.Lmyriad_m8_sub:
clc
mov ecx, 8
mov rdi, rsp
mov rsi, r12
.Lmyriad_m8_subloop:
mov rax, qword ptr [rdi]
sbb rax, qword ptr [rsi]
mov qword ptr [rdi], rax
lea rdi, [rdi+8]
lea rsi, [rsi+8]
dec ecx
jnz .Lmyriad_m8_subloop
.Lmyriad_m8_done:
xor ecx, ecx
.Lmyriad_m8_copy:
mov rax, qword ptr [rsp+rcx*8]
mov qword ptr [rbp+rcx*8], rax
inc rcx
cmp rcx, 8
jb .Lmyriad_m8_copy
add rsp, 80
pop r15
pop r14
pop r13
pop r12
pop rsi
pop rdi
pop rbp
pop rbx
ret
.p2align 4
.weak myriad_montmul32u
myriad_montmul32u:
push rbx
push rbp
push rdi
push rsi
push r12
push r13
push r14
push r15
sub rsp, 272
mov rbp, qword ptr [rsp+376]
mov r12, rcx
mov r13, rdx
mov r14, r8
mov r15, r9
xor eax, eax
mov rdi, rsp
mov ecx, 34
rep stosq
xor r8d, r8d
.Lmyriad_m32_outer:
mov rdx, qword ptr [r14+r8*8]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r15+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mov qword ptr [rsp+0], rax
mulx r9, rax, qword ptr [r15+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+8], rax
mulx r11, rax, qword ptr [r15+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+16], rax
mulx r9, rax, qword ptr [r15+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mulx r11, rax, qword ptr [r15+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+32], rax
mulx r9, rax, qword ptr [r15+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r11, rax, qword ptr [r15+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r9, rax, qword ptr [r15+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mulx r11, rax, qword ptr [r15+64]
adox rax, r9
adcx rax, qword ptr [rsp+64]
mov qword ptr [rsp+64], rax
mulx r9, rax, qword ptr [r15+72]
adox rax, r11
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+72], rax
mulx r11, rax, qword ptr [r15+80]
adox rax, r9
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+80], rax
mulx r9, rax, qword ptr [r15+88]
adox rax, r11
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r11, rax, qword ptr [r15+96]
adox rax, r9
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mulx r9, rax, qword ptr [r15+104]
adox rax, r11
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r11, rax, qword ptr [r15+112]
adox rax, r9
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r9, rax, qword ptr [r15+120]
adox rax, r11
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r11, rax, qword ptr [r15+128]
adox rax, r9
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r9, rax, qword ptr [r15+136]
adox rax, r11
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r11, rax, qword ptr [r15+144]
adox rax, r9
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r9, rax, qword ptr [r15+152]
adox rax, r11
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r11, rax, qword ptr [r15+160]
adox rax, r9
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r9, rax, qword ptr [r15+168]
adox rax, r11
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r11, rax, qword ptr [r15+176]
adox rax, r9
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r9, rax, qword ptr [r15+184]
adox rax, r11
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r11, rax, qword ptr [r15+192]
adox rax, r9
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r9, rax, qword ptr [r15+200]
adox rax, r11
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r11, rax, qword ptr [r15+208]
adox rax, r9
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r9, rax, qword ptr [r15+216]
adox rax, r11
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r11, rax, qword ptr [r15+224]
adox rax, r9
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r9, rax, qword ptr [r15+232]
adox rax, r11
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r11, rax, qword ptr [r15+240]
adox rax, r9
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r9, rax, qword ptr [r15+248]
adox rax, r11
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
add qword ptr [rsp+256], rax
adc qword ptr [rsp+264], 0
mov rdx, qword ptr [rsp]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+0], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+16], rax
mulx r11, rax, qword ptr [r12+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r12+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+32], rax
mulx r11, rax, qword ptr [r12+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r12+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+48], rax
mulx r11, rax, qword ptr [r12+64]
adox rax, r9
adcx rax, qword ptr [rsp+64]
mov qword ptr [rsp+56], rax
mulx r9, rax, qword ptr [r12+72]
adox rax, r11
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+64], rax
mulx r11, rax, qword ptr [r12+80]
adox rax, r9
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r12+88]
adox rax, r11
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+80], rax
mulx r11, rax, qword ptr [r12+96]
adox rax, r9
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r12+104]
adox rax, r11
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r12+112]
adox rax, r9
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r12+120]
adox rax, r11
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r12+128]
adox rax, r9
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r12+136]
adox rax, r11
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r12+144]
adox rax, r9
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r12+152]
adox rax, r11
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r12+160]
adox rax, r9
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r12+168]
adox rax, r11
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r12+176]
adox rax, r9
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r12+184]
adox rax, r11
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r12+192]
adox rax, r9
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r12+200]
adox rax, r11
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r12+208]
adox rax, r9
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r12+216]
adox rax, r11
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r12+224]
adox rax, r9
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r12+232]
adox rax, r11
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r12+240]
adox rax, r9
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r12+248]
adox rax, r11
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+240], rax
mov rax, r9
mov edx, 0
adcx rax, rdx
adox rax, rdx
mov rdx, qword ptr [rsp+256]
add rdx, rax
mov qword ptr [rsp+248], rdx
mov rdx, qword ptr [rsp+264]
adc rdx, 0
mov qword ptr [rsp+256], rdx
mov qword ptr [rsp+264], 0
inc r8
cmp r8, 32
jb .Lmyriad_m32_outer
mov rax, qword ptr [rsp+256]
test rax, rax
jne .Lmyriad_m32_sub
mov ecx, 31
.Lmyriad_m32_cmp:
mov rax, qword ptr [rsp+rcx*8]
mov rdx, qword ptr [r12+rcx*8]
cmp rax, rdx
ja .Lmyriad_m32_sub
jb .Lmyriad_m32_done
dec ecx
jns .Lmyriad_m32_cmp
.Lmyriad_m32_sub:
clc
mov ecx, 32
mov rdi, rsp
mov rsi, r12
.Lmyriad_m32_subloop:
mov rax, qword ptr [rdi]
sbb rax, qword ptr [rsi]
mov qword ptr [rdi], rax
lea rdi, [rdi+8]
lea rsi, [rsi+8]
dec ecx
jnz .Lmyriad_m32_subloop
.Lmyriad_m32_done:
xor ecx, ecx
.Lmyriad_m32_copy:
mov rax, qword ptr [rsp+rcx*8]
mov qword ptr [rbp+rcx*8], rax
inc rcx
cmp rcx, 32
jb .Lmyriad_m32_copy
add rsp, 272
pop r15
pop r14
pop r13
pop r12
pop rsi
pop rdi
pop rbp
pop rbx
ret
.p2align 4
.weak myriad_montsqr4u
myriad_montsqr4u:
push rbx
push rbp
push rdi
push rsi
push r12
push r13
push r14
push r15
sub rsp, 80
mov r12, rcx
mov r13, rdx
mov r14, r8
mov r15, r9
xor edi, edi
mov qword ptr [rsp], 0
mov qword ptr [rsp+56], 0
mov qword ptr [rsp+64], 0
mov qword ptr [rsp+72], 0
mov rdx, qword ptr [r14+0]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+8]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r14+16]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+16], rax
mulx r11, rax, qword ptr [r14+24]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+24], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+32], rax
mov rdx, qword ptr [r14+8]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+16]
adox rax, r9
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r14+24]
adox rax, r11
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+32], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+40], rax
mov rdx, qword ptr [r14+16]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+24]
adox rax, r9
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+48], rax
clc
mov rax, qword ptr [rsp+0]
mov rbx, qword ptr [rsp+8]
mov rcx, qword ptr [rsp+16]
mov rdx, qword ptr [rsp+24]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+0], rax
mov qword ptr [rsp+8], rbx
mov qword ptr [rsp+16], rcx
mov qword ptr [rsp+24], rdx
mov rax, qword ptr [rsp+32]
mov rbx, qword ptr [rsp+40]
mov rcx, qword ptr [rsp+48]
mov rdx, qword ptr [rsp+56]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+32], rax
mov qword ptr [rsp+40], rbx
mov qword ptr [rsp+48], rcx
mov qword ptr [rsp+56], rdx
adc qword ptr [rsp+64], 0
mov rbx, rsp
mov r10, r14
mov esi, 4
clc
mov rdx, qword ptr [r14+0]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+0]
adc rcx, rax
mov qword ptr [rsp+0], rcx
mov rcx, qword ptr [rsp+8]
adc rcx, r11
mov qword ptr [rsp+8], rcx
mov rdx, qword ptr [r14+8]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+16]
adc rcx, rax
mov qword ptr [rsp+16], rcx
mov rcx, qword ptr [rsp+24]
adc rcx, r11
mov qword ptr [rsp+24], rcx
mov rdx, qword ptr [r14+16]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+32]
adc rcx, rax
mov qword ptr [rsp+32], rcx
mov rcx, qword ptr [rsp+40]
adc rcx, r11
mov qword ptr [rsp+40], rcx
mov rdx, qword ptr [r14+24]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+48]
adc rcx, rax
mov qword ptr [rsp+48], rcx
mov rcx, qword ptr [rsp+56]
adc rcx, r11
mov qword ptr [rsp+56], rcx
adc qword ptr [rsp+64], 0
mov rbx, rsp
mov r8d, 4
.Lmyriad_sq4_redc:
mov rdx, qword ptr [rbx]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rbx+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rbx+8]
mov qword ptr [rbx+8], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rbx+16]
mov qword ptr [rbx+16], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rbx+24]
mov qword ptr [rbx+24], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
add qword ptr [rbx+32], rax
adc qword ptr [rbx+40], 0
jnc .Lmyriad_sq4_redc_next
lea rsi, [rbx+48]
.Lmyriad_sq4_redc_prop:
adc qword ptr [rsi], 0
jnc .Lmyriad_sq4_redc_next
lea rsi, [rsi+8]
jmp .Lmyriad_sq4_redc_prop
.Lmyriad_sq4_redc_next:
add rbx, 8
dec r8d
jnz .Lmyriad_sq4_redc
mov rax, qword ptr [rsp+64]
test rax, rax
jne .Lmyriad_sq4_sub
mov ecx, 3
.Lmyriad_sq4_cmp:
mov rax, qword ptr [rsp+32+rcx*8]
mov rdx, qword ptr [r12+rcx*8]
cmp rax, rdx
ja .Lmyriad_sq4_sub
jb .Lmyriad_sq4_done
dec ecx
jns .Lmyriad_sq4_cmp
.Lmyriad_sq4_sub:
clc
mov ecx, 4
lea rdi, [rsp+32]
mov rsi, r12
.Lmyriad_sq4_subloop:
mov rax, qword ptr [rdi]
sbb rax, qword ptr [rsi]
mov qword ptr [rdi], rax
lea rdi, [rdi+8]
lea rsi, [rsi+8]
dec ecx
jnz .Lmyriad_sq4_subloop
.Lmyriad_sq4_done:
xor ecx, ecx
lea rdi, [rsp+32]
.Lmyriad_sq4_copy:
mov rax, qword ptr [rdi+rcx*8]
mov qword ptr [r15+rcx*8], rax
inc rcx
cmp rcx, 4
jb .Lmyriad_sq4_copy
add rsp, 80
pop r15
pop r14
pop r13
pop r12
pop rsi
pop rdi
pop rbp
pop rbx
ret
.p2align 4
.weak myriad_montsqr8u
myriad_montsqr8u:
push rbx
push rbp
push rdi
push rsi
push r12
push r13
push r14
push r15
sub rsp, 144
mov r12, rcx
mov r13, rdx
mov r14, r8
mov r15, r9
xor edi, edi
mov qword ptr [rsp], 0
mov qword ptr [rsp+120], 0
mov qword ptr [rsp+128], 0
mov qword ptr [rsp+136], 0
mov rdx, qword ptr [r14+0]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+8]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r14+16]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+16], rax
mulx r11, rax, qword ptr [r14+24]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r14+32]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+32], rax
mulx r11, rax, qword ptr [r14+40]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r14+48]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+48], rax
mulx r11, rax, qword ptr [r14+56]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+56], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+64], rax
mov rdx, qword ptr [r14+8]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+16]
adox rax, r9
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r14+24]
adox rax, r11
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+32], rax
mulx r11, rax, qword ptr [r14+32]
adox rax, r9
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r14+40]
adox rax, r11
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r11, rax, qword ptr [r14+48]
adox rax, r9
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mulx r9, rax, qword ptr [r14+56]
adox rax, r11
adcx rax, qword ptr [rsp+64]
mov qword ptr [rsp+64], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+72], rax
mov rdx, qword ptr [r14+16]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+24]
adox rax, r9
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r14+32]
adox rax, r11
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r11, rax, qword ptr [r14+40]
adox rax, r9
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mulx r9, rax, qword ptr [r14+48]
adox rax, r11
adcx rax, qword ptr [rsp+64]
mov qword ptr [rsp+64], rax
mulx r11, rax, qword ptr [r14+56]
adox rax, r9
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+72], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+80], rax
mov rdx, qword ptr [r14+24]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+32]
adox rax, r9
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mulx r9, rax, qword ptr [r14+40]
adox rax, r11
adcx rax, qword ptr [rsp+64]
mov qword ptr [rsp+64], rax
mulx r11, rax, qword ptr [r14+48]
adox rax, r9
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r14+56]
adox rax, r11
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+80], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+88], rax
mov rdx, qword ptr [r14+32]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+40]
adox rax, r9
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r14+48]
adox rax, r11
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+80], rax
mulx r11, rax, qword ptr [r14+56]
adox rax, r9
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+96], rax
mov rdx, qword ptr [r14+40]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+48]
adox rax, r9
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+56]
adox rax, r11
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+104], rax
mov rdx, qword ptr [r14+48]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+56]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+112], rax
clc
mov rax, qword ptr [rsp+0]
mov rbx, qword ptr [rsp+8]
mov rcx, qword ptr [rsp+16]
mov rdx, qword ptr [rsp+24]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+0], rax
mov qword ptr [rsp+8], rbx
mov qword ptr [rsp+16], rcx
mov qword ptr [rsp+24], rdx
mov rax, qword ptr [rsp+32]
mov rbx, qword ptr [rsp+40]
mov rcx, qword ptr [rsp+48]
mov rdx, qword ptr [rsp+56]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+32], rax
mov qword ptr [rsp+40], rbx
mov qword ptr [rsp+48], rcx
mov qword ptr [rsp+56], rdx
mov rax, qword ptr [rsp+64]
mov rbx, qword ptr [rsp+72]
mov rcx, qword ptr [rsp+80]
mov rdx, qword ptr [rsp+88]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+64], rax
mov qword ptr [rsp+72], rbx
mov qword ptr [rsp+80], rcx
mov qword ptr [rsp+88], rdx
mov rax, qword ptr [rsp+96]
mov rbx, qword ptr [rsp+104]
mov rcx, qword ptr [rsp+112]
mov rdx, qword ptr [rsp+120]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+96], rax
mov qword ptr [rsp+104], rbx
mov qword ptr [rsp+112], rcx
mov qword ptr [rsp+120], rdx
adc qword ptr [rsp+128], 0
mov rbx, rsp
mov r10, r14
mov esi, 8
clc
mov rdx, qword ptr [r14+0]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+0]
adc rcx, rax
mov qword ptr [rsp+0], rcx
mov rcx, qword ptr [rsp+8]
adc rcx, r11
mov qword ptr [rsp+8], rcx
mov rdx, qword ptr [r14+8]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+16]
adc rcx, rax
mov qword ptr [rsp+16], rcx
mov rcx, qword ptr [rsp+24]
adc rcx, r11
mov qword ptr [rsp+24], rcx
mov rdx, qword ptr [r14+16]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+32]
adc rcx, rax
mov qword ptr [rsp+32], rcx
mov rcx, qword ptr [rsp+40]
adc rcx, r11
mov qword ptr [rsp+40], rcx
mov rdx, qword ptr [r14+24]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+48]
adc rcx, rax
mov qword ptr [rsp+48], rcx
mov rcx, qword ptr [rsp+56]
adc rcx, r11
mov qword ptr [rsp+56], rcx
mov rdx, qword ptr [r14+32]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+64]
adc rcx, rax
mov qword ptr [rsp+64], rcx
mov rcx, qword ptr [rsp+72]
adc rcx, r11
mov qword ptr [rsp+72], rcx
mov rdx, qword ptr [r14+40]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+80]
adc rcx, rax
mov qword ptr [rsp+80], rcx
mov rcx, qword ptr [rsp+88]
adc rcx, r11
mov qword ptr [rsp+88], rcx
mov rdx, qword ptr [r14+48]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+96]
adc rcx, rax
mov qword ptr [rsp+96], rcx
mov rcx, qword ptr [rsp+104]
adc rcx, r11
mov qword ptr [rsp+104], rcx
mov rdx, qword ptr [r14+56]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+112]
adc rcx, rax
mov qword ptr [rsp+112], rcx
mov rcx, qword ptr [rsp+120]
adc rcx, r11
mov qword ptr [rsp+120], rcx
adc qword ptr [rsp+128], 0
mov rbx, rsp
mov r8d, 8
.Lmyriad_sq8_redc:
mov rdx, qword ptr [rbx]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rbx+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rbx+8]
mov qword ptr [rbx+8], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rbx+16]
mov qword ptr [rbx+16], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rbx+24]
mov qword ptr [rbx+24], rax
mulx r11, rax, qword ptr [r12+32]
adox rax, r9
adcx rax, qword ptr [rbx+32]
mov qword ptr [rbx+32], rax
mulx r9, rax, qword ptr [r12+40]
adox rax, r11
adcx rax, qword ptr [rbx+40]
mov qword ptr [rbx+40], rax
mulx r11, rax, qword ptr [r12+48]
adox rax, r9
adcx rax, qword ptr [rbx+48]
mov qword ptr [rbx+48], rax
mulx r9, rax, qword ptr [r12+56]
adox rax, r11
adcx rax, qword ptr [rbx+56]
mov qword ptr [rbx+56], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
add qword ptr [rbx+64], rax
adc qword ptr [rbx+72], 0
jnc .Lmyriad_sq8_redc_next
lea rsi, [rbx+80]
.Lmyriad_sq8_redc_prop:
adc qword ptr [rsi], 0
jnc .Lmyriad_sq8_redc_next
lea rsi, [rsi+8]
jmp .Lmyriad_sq8_redc_prop
.Lmyriad_sq8_redc_next:
add rbx, 8
dec r8d
jnz .Lmyriad_sq8_redc
mov rax, qword ptr [rsp+128]
test rax, rax
jne .Lmyriad_sq8_sub
mov ecx, 7
.Lmyriad_sq8_cmp:
mov rax, qword ptr [rsp+64+rcx*8]
mov rdx, qword ptr [r12+rcx*8]
cmp rax, rdx
ja .Lmyriad_sq8_sub
jb .Lmyriad_sq8_done
dec ecx
jns .Lmyriad_sq8_cmp
.Lmyriad_sq8_sub:
clc
mov ecx, 8
lea rdi, [rsp+64]
mov rsi, r12
.Lmyriad_sq8_subloop:
mov rax, qword ptr [rdi]
sbb rax, qword ptr [rsi]
mov qword ptr [rdi], rax
lea rdi, [rdi+8]
lea rsi, [rsi+8]
dec ecx
jnz .Lmyriad_sq8_subloop
.Lmyriad_sq8_done:
xor ecx, ecx
lea rdi, [rsp+64]
.Lmyriad_sq8_copy:
mov rax, qword ptr [rdi+rcx*8]
mov qword ptr [r15+rcx*8], rax
inc rcx
cmp rcx, 8
jb .Lmyriad_sq8_copy
add rsp, 144
pop r15
pop r14
pop r13
pop r12
pop rsi
pop rdi
pop rbp
pop rbx
ret
.p2align 4
.weak myriad_montsqr16u
myriad_montsqr16u:
push rbx
push rbp
push rdi
push rsi
push r12
push r13
push r14
push r15
sub rsp, 272
mov r12, rcx
mov r13, rdx
mov r14, r8
mov r15, r9
xor edi, edi
mov qword ptr [rsp], 0
mov qword ptr [rsp+248], 0
mov qword ptr [rsp+256], 0
mov qword ptr [rsp+264], 0
mov rdx, qword ptr [r14+0]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+8]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r14+16]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+16], rax
mulx r11, rax, qword ptr [r14+24]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r14+32]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+32], rax
mulx r11, rax, qword ptr [r14+40]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r14+48]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+48], rax
mulx r11, rax, qword ptr [r14+56]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+56], rax
mulx r9, rax, qword ptr [r14+64]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+64], rax
mulx r11, rax, qword ptr [r14+72]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r14+80]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+80], rax
mulx r11, rax, qword ptr [r14+88]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+96]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+120], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+128], rax
mov rdx, qword ptr [r14+8]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+16]
adox rax, r9
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r14+24]
adox rax, r11
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+32], rax
mulx r11, rax, qword ptr [r14+32]
adox rax, r9
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r14+40]
adox rax, r11
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r11, rax, qword ptr [r14+48]
adox rax, r9
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mulx r9, rax, qword ptr [r14+56]
adox rax, r11
adcx rax, qword ptr [rsp+64]
mov qword ptr [rsp+64], rax
mulx r11, rax, qword ptr [r14+64]
adox rax, r9
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r14+72]
adox rax, r11
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+80], rax
mulx r11, rax, qword ptr [r14+80]
adox rax, r9
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+88]
adox rax, r11
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r14+96]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+104]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+136], rax
mov rdx, qword ptr [r14+16]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+24]
adox rax, r9
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r14+32]
adox rax, r11
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r11, rax, qword ptr [r14+40]
adox rax, r9
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mulx r9, rax, qword ptr [r14+48]
adox rax, r11
adcx rax, qword ptr [rsp+64]
mov qword ptr [rsp+64], rax
mulx r11, rax, qword ptr [r14+56]
adox rax, r9
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r14+64]
adox rax, r11
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+80], rax
mulx r11, rax, qword ptr [r14+72]
adox rax, r9
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+80]
adox rax, r11
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r14+88]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+96]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+144], rax
mov rdx, qword ptr [r14+24]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+32]
adox rax, r9
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mulx r9, rax, qword ptr [r14+40]
adox rax, r11
adcx rax, qword ptr [rsp+64]
mov qword ptr [rsp+64], rax
mulx r11, rax, qword ptr [r14+48]
adox rax, r9
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r14+56]
adox rax, r11
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+80], rax
mulx r11, rax, qword ptr [r14+64]
adox rax, r9
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+72]
adox rax, r11
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r14+80]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+88]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+96]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+104]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+152], rax
mov rdx, qword ptr [r14+32]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+40]
adox rax, r9
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r14+48]
adox rax, r11
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+80], rax
mulx r11, rax, qword ptr [r14+56]
adox rax, r9
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+64]
adox rax, r11
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r14+72]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+80]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+88]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+96]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+160], rax
mov rdx, qword ptr [r14+40]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+48]
adox rax, r9
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+56]
adox rax, r11
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r14+64]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+72]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+80]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+88]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+96]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+104]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+168], rax
mov rdx, qword ptr [r14+48]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+56]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+64]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+72]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+80]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+88]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+96]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+176], rax
mov rdx, qword ptr [r14+56]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+64]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+72]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+80]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+88]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+96]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+104]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+184], rax
mov rdx, qword ptr [r14+64]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+72]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+80]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+88]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+96]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+192], rax
mov rdx, qword ptr [r14+72]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+80]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+88]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+96]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+104]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+200], rax
mov rdx, qword ptr [r14+80]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+88]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+96]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+208], rax
mov rdx, qword ptr [r14+88]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+96]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+104]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+216], rax
mov rdx, qword ptr [r14+96]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+224], rax
mov rdx, qword ptr [r14+104]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+232], rax
mov rdx, qword ptr [r14+112]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+240], rax
clc
mov rax, qword ptr [rsp+0]
mov rbx, qword ptr [rsp+8]
mov rcx, qword ptr [rsp+16]
mov rdx, qword ptr [rsp+24]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+0], rax
mov qword ptr [rsp+8], rbx
mov qword ptr [rsp+16], rcx
mov qword ptr [rsp+24], rdx
mov rax, qword ptr [rsp+32]
mov rbx, qword ptr [rsp+40]
mov rcx, qword ptr [rsp+48]
mov rdx, qword ptr [rsp+56]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+32], rax
mov qword ptr [rsp+40], rbx
mov qword ptr [rsp+48], rcx
mov qword ptr [rsp+56], rdx
mov rax, qword ptr [rsp+64]
mov rbx, qword ptr [rsp+72]
mov rcx, qword ptr [rsp+80]
mov rdx, qword ptr [rsp+88]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+64], rax
mov qword ptr [rsp+72], rbx
mov qword ptr [rsp+80], rcx
mov qword ptr [rsp+88], rdx
mov rax, qword ptr [rsp+96]
mov rbx, qword ptr [rsp+104]
mov rcx, qword ptr [rsp+112]
mov rdx, qword ptr [rsp+120]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+96], rax
mov qword ptr [rsp+104], rbx
mov qword ptr [rsp+112], rcx
mov qword ptr [rsp+120], rdx
mov rax, qword ptr [rsp+128]
mov rbx, qword ptr [rsp+136]
mov rcx, qword ptr [rsp+144]
mov rdx, qword ptr [rsp+152]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+128], rax
mov qword ptr [rsp+136], rbx
mov qword ptr [rsp+144], rcx
mov qword ptr [rsp+152], rdx
mov rax, qword ptr [rsp+160]
mov rbx, qword ptr [rsp+168]
mov rcx, qword ptr [rsp+176]
mov rdx, qword ptr [rsp+184]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+160], rax
mov qword ptr [rsp+168], rbx
mov qword ptr [rsp+176], rcx
mov qword ptr [rsp+184], rdx
mov rax, qword ptr [rsp+192]
mov rbx, qword ptr [rsp+200]
mov rcx, qword ptr [rsp+208]
mov rdx, qword ptr [rsp+216]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+192], rax
mov qword ptr [rsp+200], rbx
mov qword ptr [rsp+208], rcx
mov qword ptr [rsp+216], rdx
mov rax, qword ptr [rsp+224]
mov rbx, qword ptr [rsp+232]
mov rcx, qword ptr [rsp+240]
mov rdx, qword ptr [rsp+248]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+224], rax
mov qword ptr [rsp+232], rbx
mov qword ptr [rsp+240], rcx
mov qword ptr [rsp+248], rdx
adc qword ptr [rsp+256], 0
mov rbx, rsp
mov r10, r14
mov esi, 16
clc
mov rdx, qword ptr [r14+0]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+0]
adc rcx, rax
mov qword ptr [rsp+0], rcx
mov rcx, qword ptr [rsp+8]
adc rcx, r11
mov qword ptr [rsp+8], rcx
mov rdx, qword ptr [r14+8]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+16]
adc rcx, rax
mov qword ptr [rsp+16], rcx
mov rcx, qword ptr [rsp+24]
adc rcx, r11
mov qword ptr [rsp+24], rcx
mov rdx, qword ptr [r14+16]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+32]
adc rcx, rax
mov qword ptr [rsp+32], rcx
mov rcx, qword ptr [rsp+40]
adc rcx, r11
mov qword ptr [rsp+40], rcx
mov rdx, qword ptr [r14+24]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+48]
adc rcx, rax
mov qword ptr [rsp+48], rcx
mov rcx, qword ptr [rsp+56]
adc rcx, r11
mov qword ptr [rsp+56], rcx
mov rdx, qword ptr [r14+32]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+64]
adc rcx, rax
mov qword ptr [rsp+64], rcx
mov rcx, qword ptr [rsp+72]
adc rcx, r11
mov qword ptr [rsp+72], rcx
mov rdx, qword ptr [r14+40]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+80]
adc rcx, rax
mov qword ptr [rsp+80], rcx
mov rcx, qword ptr [rsp+88]
adc rcx, r11
mov qword ptr [rsp+88], rcx
mov rdx, qword ptr [r14+48]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+96]
adc rcx, rax
mov qword ptr [rsp+96], rcx
mov rcx, qword ptr [rsp+104]
adc rcx, r11
mov qword ptr [rsp+104], rcx
mov rdx, qword ptr [r14+56]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+112]
adc rcx, rax
mov qword ptr [rsp+112], rcx
mov rcx, qword ptr [rsp+120]
adc rcx, r11
mov qword ptr [rsp+120], rcx
mov rdx, qword ptr [r14+64]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+128]
adc rcx, rax
mov qword ptr [rsp+128], rcx
mov rcx, qword ptr [rsp+136]
adc rcx, r11
mov qword ptr [rsp+136], rcx
mov rdx, qword ptr [r14+72]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+144]
adc rcx, rax
mov qword ptr [rsp+144], rcx
mov rcx, qword ptr [rsp+152]
adc rcx, r11
mov qword ptr [rsp+152], rcx
mov rdx, qword ptr [r14+80]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+160]
adc rcx, rax
mov qword ptr [rsp+160], rcx
mov rcx, qword ptr [rsp+168]
adc rcx, r11
mov qword ptr [rsp+168], rcx
mov rdx, qword ptr [r14+88]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+176]
adc rcx, rax
mov qword ptr [rsp+176], rcx
mov rcx, qword ptr [rsp+184]
adc rcx, r11
mov qword ptr [rsp+184], rcx
mov rdx, qword ptr [r14+96]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+192]
adc rcx, rax
mov qword ptr [rsp+192], rcx
mov rcx, qword ptr [rsp+200]
adc rcx, r11
mov qword ptr [rsp+200], rcx
mov rdx, qword ptr [r14+104]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+208]
adc rcx, rax
mov qword ptr [rsp+208], rcx
mov rcx, qword ptr [rsp+216]
adc rcx, r11
mov qword ptr [rsp+216], rcx
mov rdx, qword ptr [r14+112]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+224]
adc rcx, rax
mov qword ptr [rsp+224], rcx
mov rcx, qword ptr [rsp+232]
adc rcx, r11
mov qword ptr [rsp+232], rcx
mov rdx, qword ptr [r14+120]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+240]
adc rcx, rax
mov qword ptr [rsp+240], rcx
mov rcx, qword ptr [rsp+248]
adc rcx, r11
mov qword ptr [rsp+248], rcx
adc qword ptr [rsp+256], 0
mov rbx, rsp
mov r8d, 16
.Lmyriad_sq16_redc:
mov rdx, qword ptr [rbx]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rbx+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rbx+8]
mov qword ptr [rbx+8], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rbx+16]
mov qword ptr [rbx+16], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rbx+24]
mov qword ptr [rbx+24], rax
mulx r11, rax, qword ptr [r12+32]
adox rax, r9
adcx rax, qword ptr [rbx+32]
mov qword ptr [rbx+32], rax
mulx r9, rax, qword ptr [r12+40]
adox rax, r11
adcx rax, qword ptr [rbx+40]
mov qword ptr [rbx+40], rax
mulx r11, rax, qword ptr [r12+48]
adox rax, r9
adcx rax, qword ptr [rbx+48]
mov qword ptr [rbx+48], rax
mulx r9, rax, qword ptr [r12+56]
adox rax, r11
adcx rax, qword ptr [rbx+56]
mov qword ptr [rbx+56], rax
mulx r11, rax, qword ptr [r12+64]
adox rax, r9
adcx rax, qword ptr [rbx+64]
mov qword ptr [rbx+64], rax
mulx r9, rax, qword ptr [r12+72]
adox rax, r11
adcx rax, qword ptr [rbx+72]
mov qword ptr [rbx+72], rax
mulx r11, rax, qword ptr [r12+80]
adox rax, r9
adcx rax, qword ptr [rbx+80]
mov qword ptr [rbx+80], rax
mulx r9, rax, qword ptr [r12+88]
adox rax, r11
adcx rax, qword ptr [rbx+88]
mov qword ptr [rbx+88], rax
mulx r11, rax, qword ptr [r12+96]
adox rax, r9
adcx rax, qword ptr [rbx+96]
mov qword ptr [rbx+96], rax
mulx r9, rax, qword ptr [r12+104]
adox rax, r11
adcx rax, qword ptr [rbx+104]
mov qword ptr [rbx+104], rax
mulx r11, rax, qword ptr [r12+112]
adox rax, r9
adcx rax, qword ptr [rbx+112]
mov qword ptr [rbx+112], rax
mulx r9, rax, qword ptr [r12+120]
adox rax, r11
adcx rax, qword ptr [rbx+120]
mov qword ptr [rbx+120], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
add qword ptr [rbx+128], rax
adc qword ptr [rbx+136], 0
jnc .Lmyriad_sq16_redc_next
lea rsi, [rbx+144]
.Lmyriad_sq16_redc_prop:
adc qword ptr [rsi], 0
jnc .Lmyriad_sq16_redc_next
lea rsi, [rsi+8]
jmp .Lmyriad_sq16_redc_prop
.Lmyriad_sq16_redc_next:
add rbx, 8
dec r8d
jnz .Lmyriad_sq16_redc
mov rax, qword ptr [rsp+256]
test rax, rax
jne .Lmyriad_sq16_sub
mov ecx, 15
.Lmyriad_sq16_cmp:
mov rax, qword ptr [rsp+128+rcx*8]
mov rdx, qword ptr [r12+rcx*8]
cmp rax, rdx
ja .Lmyriad_sq16_sub
jb .Lmyriad_sq16_done
dec ecx
jns .Lmyriad_sq16_cmp
.Lmyriad_sq16_sub:
clc
mov ecx, 16
lea rdi, [rsp+128]
mov rsi, r12
.Lmyriad_sq16_subloop:
mov rax, qword ptr [rdi]
sbb rax, qword ptr [rsi]
mov qword ptr [rdi], rax
lea rdi, [rdi+8]
lea rsi, [rsi+8]
dec ecx
jnz .Lmyriad_sq16_subloop
.Lmyriad_sq16_done:
xor ecx, ecx
lea rdi, [rsp+128]
.Lmyriad_sq16_copy:
mov rax, qword ptr [rdi+rcx*8]
mov qword ptr [r15+rcx*8], rax
inc rcx
cmp rcx, 16
jb .Lmyriad_sq16_copy
add rsp, 272
pop r15
pop r14
pop r13
pop r12
pop rsi
pop rdi
pop rbp
pop rbx
ret
.p2align 4
.weak myriad_montsqr32u
myriad_montsqr32u:
push rbx
push rbp
push rdi
push rsi
push r12
push r13
push r14
push r15
sub rsp, 528
mov r12, rcx
mov r13, rdx
mov r14, r8
mov r15, r9
xor edi, edi
mov qword ptr [rsp], 0
mov qword ptr [rsp+504], 0
mov qword ptr [rsp+512], 0
mov qword ptr [rsp+520], 0
mov rdx, qword ptr [r14+0]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+8]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r14+16]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+16], rax
mulx r11, rax, qword ptr [r14+24]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r14+32]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+32], rax
mulx r11, rax, qword ptr [r14+40]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r14+48]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+48], rax
mulx r11, rax, qword ptr [r14+56]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+56], rax
mulx r9, rax, qword ptr [r14+64]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+64], rax
mulx r11, rax, qword ptr [r14+72]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r14+80]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+80], rax
mulx r11, rax, qword ptr [r14+88]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+96]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+128]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+136]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+144]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, rdi
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+248], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+256], rax
mov rdx, qword ptr [r14+8]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+16]
adox rax, r9
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r14+24]
adox rax, r11
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+32], rax
mulx r11, rax, qword ptr [r14+32]
adox rax, r9
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r14+40]
adox rax, r11
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r11, rax, qword ptr [r14+48]
adox rax, r9
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mulx r9, rax, qword ptr [r14+56]
adox rax, r11
adcx rax, qword ptr [rsp+64]
mov qword ptr [rsp+64], rax
mulx r11, rax, qword ptr [r14+64]
adox rax, r9
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r14+72]
adox rax, r11
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+80], rax
mulx r11, rax, qword ptr [r14+80]
adox rax, r9
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+88]
adox rax, r11
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r14+96]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+104]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+128]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+136]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+144]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+152]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+264], rax
mov rdx, qword ptr [r14+16]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+24]
adox rax, r9
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r14+32]
adox rax, r11
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r11, rax, qword ptr [r14+40]
adox rax, r9
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mulx r9, rax, qword ptr [r14+48]
adox rax, r11
adcx rax, qword ptr [rsp+64]
mov qword ptr [rsp+64], rax
mulx r11, rax, qword ptr [r14+56]
adox rax, r9
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r14+64]
adox rax, r11
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+80], rax
mulx r11, rax, qword ptr [r14+72]
adox rax, r9
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+80]
adox rax, r11
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r14+88]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+96]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+128]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+136]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+144]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+272], rax
mov rdx, qword ptr [r14+24]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+32]
adox rax, r9
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mulx r9, rax, qword ptr [r14+40]
adox rax, r11
adcx rax, qword ptr [rsp+64]
mov qword ptr [rsp+64], rax
mulx r11, rax, qword ptr [r14+48]
adox rax, r9
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r14+56]
adox rax, r11
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+80], rax
mulx r11, rax, qword ptr [r14+64]
adox rax, r9
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+72]
adox rax, r11
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r14+80]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+88]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+96]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+104]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+128]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+136]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+144]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+152]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+280], rax
mov rdx, qword ptr [r14+32]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+40]
adox rax, r9
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r14+48]
adox rax, r11
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+80], rax
mulx r11, rax, qword ptr [r14+56]
adox rax, r9
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+64]
adox rax, r11
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r14+72]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+80]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+88]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+96]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+128]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+136]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+144]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+288], rax
mov rdx, qword ptr [r14+40]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+48]
adox rax, r9
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+56]
adox rax, r11
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r14+64]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+72]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+80]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+88]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+96]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+104]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+128]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+136]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+144]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+152]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+296], rax
mov rdx, qword ptr [r14+48]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+56]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+64]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+72]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+80]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+88]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+96]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+128]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+136]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+144]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+304], rax
mov rdx, qword ptr [r14+56]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+64]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+72]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+80]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+88]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+96]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+104]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+128]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+136]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+144]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+152]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+312], rax
mov rdx, qword ptr [r14+64]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+72]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+80]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+88]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+96]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+128]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+136]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+144]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+320], rax
mov rdx, qword ptr [r14+72]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+80]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+88]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+96]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+104]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+128]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+136]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+144]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+152]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+328], rax
mov rdx, qword ptr [r14+80]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+88]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+96]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+128]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+136]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+144]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+336], rax
mov rdx, qword ptr [r14+88]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+96]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+104]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+128]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+136]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+144]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+152]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+344], rax
mov rdx, qword ptr [r14+96]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+128]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+136]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+144]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+352], rax
mov rdx, qword ptr [r14+104]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+128]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+136]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+144]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+152]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+360], rax
mov rdx, qword ptr [r14+112]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+128]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+136]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+144]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+368], rax
mov rdx, qword ptr [r14+120]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+128]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+136]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+144]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+152]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+368]
mov qword ptr [rsp+368], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+376], rax
mov rdx, qword ptr [r14+128]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+136]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+144]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+368]
mov qword ptr [rsp+368], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+376]
mov qword ptr [rsp+376], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+384], rax
mov rdx, qword ptr [r14+136]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+144]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+152]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+368]
mov qword ptr [rsp+368], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+376]
mov qword ptr [rsp+376], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+384]
mov qword ptr [rsp+384], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+392], rax
mov rdx, qword ptr [r14+144]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+368]
mov qword ptr [rsp+368], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+376]
mov qword ptr [rsp+376], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+384]
mov qword ptr [rsp+384], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+392]
mov qword ptr [rsp+392], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+400], rax
mov rdx, qword ptr [r14+152]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+368]
mov qword ptr [rsp+368], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+376]
mov qword ptr [rsp+376], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+384]
mov qword ptr [rsp+384], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+392]
mov qword ptr [rsp+392], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+400]
mov qword ptr [rsp+400], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+408], rax
mov rdx, qword ptr [r14+160]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+368]
mov qword ptr [rsp+368], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+376]
mov qword ptr [rsp+376], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+384]
mov qword ptr [rsp+384], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+392]
mov qword ptr [rsp+392], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+400]
mov qword ptr [rsp+400], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+408]
mov qword ptr [rsp+408], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+416], rax
mov rdx, qword ptr [r14+168]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+368]
mov qword ptr [rsp+368], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+376]
mov qword ptr [rsp+376], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+384]
mov qword ptr [rsp+384], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+392]
mov qword ptr [rsp+392], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+400]
mov qword ptr [rsp+400], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+408]
mov qword ptr [rsp+408], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+416]
mov qword ptr [rsp+416], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+424], rax
mov rdx, qword ptr [r14+176]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+368]
mov qword ptr [rsp+368], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+376]
mov qword ptr [rsp+376], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+384]
mov qword ptr [rsp+384], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+392]
mov qword ptr [rsp+392], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+400]
mov qword ptr [rsp+400], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+408]
mov qword ptr [rsp+408], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+416]
mov qword ptr [rsp+416], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+424]
mov qword ptr [rsp+424], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+432], rax
mov rdx, qword ptr [r14+184]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+376]
mov qword ptr [rsp+376], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+384]
mov qword ptr [rsp+384], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+392]
mov qword ptr [rsp+392], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+400]
mov qword ptr [rsp+400], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+408]
mov qword ptr [rsp+408], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+416]
mov qword ptr [rsp+416], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+424]
mov qword ptr [rsp+424], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+432]
mov qword ptr [rsp+432], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+440], rax
mov rdx, qword ptr [r14+192]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+392]
mov qword ptr [rsp+392], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+400]
mov qword ptr [rsp+400], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+408]
mov qword ptr [rsp+408], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+416]
mov qword ptr [rsp+416], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+424]
mov qword ptr [rsp+424], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+432]
mov qword ptr [rsp+432], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+440]
mov qword ptr [rsp+440], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+448], rax
mov rdx, qword ptr [r14+200]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+408]
mov qword ptr [rsp+408], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+416]
mov qword ptr [rsp+416], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+424]
mov qword ptr [rsp+424], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+432]
mov qword ptr [rsp+432], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+440]
mov qword ptr [rsp+440], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+448]
mov qword ptr [rsp+448], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+456], rax
mov rdx, qword ptr [r14+208]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+424]
mov qword ptr [rsp+424], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+432]
mov qword ptr [rsp+432], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+440]
mov qword ptr [rsp+440], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+448]
mov qword ptr [rsp+448], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+456]
mov qword ptr [rsp+456], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+464], rax
mov rdx, qword ptr [r14+216]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+440]
mov qword ptr [rsp+440], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+448]
mov qword ptr [rsp+448], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+456]
mov qword ptr [rsp+456], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+464]
mov qword ptr [rsp+464], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+472], rax
mov rdx, qword ptr [r14+224]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+456]
mov qword ptr [rsp+456], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+464]
mov qword ptr [rsp+464], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+472]
mov qword ptr [rsp+472], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+480], rax
mov rdx, qword ptr [r14+232]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+472]
mov qword ptr [rsp+472], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+480]
mov qword ptr [rsp+480], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+488], rax
mov rdx, qword ptr [r14+240]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+488]
mov qword ptr [rsp+488], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+496], rax
clc
mov rax, qword ptr [rsp+0]
mov rbx, qword ptr [rsp+8]
mov rcx, qword ptr [rsp+16]
mov rdx, qword ptr [rsp+24]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+0], rax
mov qword ptr [rsp+8], rbx
mov qword ptr [rsp+16], rcx
mov qword ptr [rsp+24], rdx
mov rax, qword ptr [rsp+32]
mov rbx, qword ptr [rsp+40]
mov rcx, qword ptr [rsp+48]
mov rdx, qword ptr [rsp+56]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+32], rax
mov qword ptr [rsp+40], rbx
mov qword ptr [rsp+48], rcx
mov qword ptr [rsp+56], rdx
mov rax, qword ptr [rsp+64]
mov rbx, qword ptr [rsp+72]
mov rcx, qword ptr [rsp+80]
mov rdx, qword ptr [rsp+88]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+64], rax
mov qword ptr [rsp+72], rbx
mov qword ptr [rsp+80], rcx
mov qword ptr [rsp+88], rdx
mov rax, qword ptr [rsp+96]
mov rbx, qword ptr [rsp+104]
mov rcx, qword ptr [rsp+112]
mov rdx, qword ptr [rsp+120]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+96], rax
mov qword ptr [rsp+104], rbx
mov qword ptr [rsp+112], rcx
mov qword ptr [rsp+120], rdx
mov rax, qword ptr [rsp+128]
mov rbx, qword ptr [rsp+136]
mov rcx, qword ptr [rsp+144]
mov rdx, qword ptr [rsp+152]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+128], rax
mov qword ptr [rsp+136], rbx
mov qword ptr [rsp+144], rcx
mov qword ptr [rsp+152], rdx
mov rax, qword ptr [rsp+160]
mov rbx, qword ptr [rsp+168]
mov rcx, qword ptr [rsp+176]
mov rdx, qword ptr [rsp+184]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+160], rax
mov qword ptr [rsp+168], rbx
mov qword ptr [rsp+176], rcx
mov qword ptr [rsp+184], rdx
mov rax, qword ptr [rsp+192]
mov rbx, qword ptr [rsp+200]
mov rcx, qword ptr [rsp+208]
mov rdx, qword ptr [rsp+216]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+192], rax
mov qword ptr [rsp+200], rbx
mov qword ptr [rsp+208], rcx
mov qword ptr [rsp+216], rdx
mov rax, qword ptr [rsp+224]
mov rbx, qword ptr [rsp+232]
mov rcx, qword ptr [rsp+240]
mov rdx, qword ptr [rsp+248]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+224], rax
mov qword ptr [rsp+232], rbx
mov qword ptr [rsp+240], rcx
mov qword ptr [rsp+248], rdx
mov rax, qword ptr [rsp+256]
mov rbx, qword ptr [rsp+264]
mov rcx, qword ptr [rsp+272]
mov rdx, qword ptr [rsp+280]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+256], rax
mov qword ptr [rsp+264], rbx
mov qword ptr [rsp+272], rcx
mov qword ptr [rsp+280], rdx
mov rax, qword ptr [rsp+288]
mov rbx, qword ptr [rsp+296]
mov rcx, qword ptr [rsp+304]
mov rdx, qword ptr [rsp+312]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+288], rax
mov qword ptr [rsp+296], rbx
mov qword ptr [rsp+304], rcx
mov qword ptr [rsp+312], rdx
mov rax, qword ptr [rsp+320]
mov rbx, qword ptr [rsp+328]
mov rcx, qword ptr [rsp+336]
mov rdx, qword ptr [rsp+344]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+320], rax
mov qword ptr [rsp+328], rbx
mov qword ptr [rsp+336], rcx
mov qword ptr [rsp+344], rdx
mov rax, qword ptr [rsp+352]
mov rbx, qword ptr [rsp+360]
mov rcx, qword ptr [rsp+368]
mov rdx, qword ptr [rsp+376]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+352], rax
mov qword ptr [rsp+360], rbx
mov qword ptr [rsp+368], rcx
mov qword ptr [rsp+376], rdx
mov rax, qword ptr [rsp+384]
mov rbx, qword ptr [rsp+392]
mov rcx, qword ptr [rsp+400]
mov rdx, qword ptr [rsp+408]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+384], rax
mov qword ptr [rsp+392], rbx
mov qword ptr [rsp+400], rcx
mov qword ptr [rsp+408], rdx
mov rax, qword ptr [rsp+416]
mov rbx, qword ptr [rsp+424]
mov rcx, qword ptr [rsp+432]
mov rdx, qword ptr [rsp+440]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+416], rax
mov qword ptr [rsp+424], rbx
mov qword ptr [rsp+432], rcx
mov qword ptr [rsp+440], rdx
mov rax, qword ptr [rsp+448]
mov rbx, qword ptr [rsp+456]
mov rcx, qword ptr [rsp+464]
mov rdx, qword ptr [rsp+472]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+448], rax
mov qword ptr [rsp+456], rbx
mov qword ptr [rsp+464], rcx
mov qword ptr [rsp+472], rdx
mov rax, qword ptr [rsp+480]
mov rbx, qword ptr [rsp+488]
mov rcx, qword ptr [rsp+496]
mov rdx, qword ptr [rsp+504]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+480], rax
mov qword ptr [rsp+488], rbx
mov qword ptr [rsp+496], rcx
mov qword ptr [rsp+504], rdx
adc qword ptr [rsp+512], 0
mov rbx, rsp
mov r10, r14
mov esi, 32
clc
mov rdx, qword ptr [r14+0]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+0]
adc rcx, rax
mov qword ptr [rsp+0], rcx
mov rcx, qword ptr [rsp+8]
adc rcx, r11
mov qword ptr [rsp+8], rcx
mov rdx, qword ptr [r14+8]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+16]
adc rcx, rax
mov qword ptr [rsp+16], rcx
mov rcx, qword ptr [rsp+24]
adc rcx, r11
mov qword ptr [rsp+24], rcx
mov rdx, qword ptr [r14+16]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+32]
adc rcx, rax
mov qword ptr [rsp+32], rcx
mov rcx, qword ptr [rsp+40]
adc rcx, r11
mov qword ptr [rsp+40], rcx
mov rdx, qword ptr [r14+24]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+48]
adc rcx, rax
mov qword ptr [rsp+48], rcx
mov rcx, qword ptr [rsp+56]
adc rcx, r11
mov qword ptr [rsp+56], rcx
mov rdx, qword ptr [r14+32]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+64]
adc rcx, rax
mov qword ptr [rsp+64], rcx
mov rcx, qword ptr [rsp+72]
adc rcx, r11
mov qword ptr [rsp+72], rcx
mov rdx, qword ptr [r14+40]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+80]
adc rcx, rax
mov qword ptr [rsp+80], rcx
mov rcx, qword ptr [rsp+88]
adc rcx, r11
mov qword ptr [rsp+88], rcx
mov rdx, qword ptr [r14+48]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+96]
adc rcx, rax
mov qword ptr [rsp+96], rcx
mov rcx, qword ptr [rsp+104]
adc rcx, r11
mov qword ptr [rsp+104], rcx
mov rdx, qword ptr [r14+56]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+112]
adc rcx, rax
mov qword ptr [rsp+112], rcx
mov rcx, qword ptr [rsp+120]
adc rcx, r11
mov qword ptr [rsp+120], rcx
mov rdx, qword ptr [r14+64]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+128]
adc rcx, rax
mov qword ptr [rsp+128], rcx
mov rcx, qword ptr [rsp+136]
adc rcx, r11
mov qword ptr [rsp+136], rcx
mov rdx, qword ptr [r14+72]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+144]
adc rcx, rax
mov qword ptr [rsp+144], rcx
mov rcx, qword ptr [rsp+152]
adc rcx, r11
mov qword ptr [rsp+152], rcx
mov rdx, qword ptr [r14+80]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+160]
adc rcx, rax
mov qword ptr [rsp+160], rcx
mov rcx, qword ptr [rsp+168]
adc rcx, r11
mov qword ptr [rsp+168], rcx
mov rdx, qword ptr [r14+88]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+176]
adc rcx, rax
mov qword ptr [rsp+176], rcx
mov rcx, qword ptr [rsp+184]
adc rcx, r11
mov qword ptr [rsp+184], rcx
mov rdx, qword ptr [r14+96]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+192]
adc rcx, rax
mov qword ptr [rsp+192], rcx
mov rcx, qword ptr [rsp+200]
adc rcx, r11
mov qword ptr [rsp+200], rcx
mov rdx, qword ptr [r14+104]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+208]
adc rcx, rax
mov qword ptr [rsp+208], rcx
mov rcx, qword ptr [rsp+216]
adc rcx, r11
mov qword ptr [rsp+216], rcx
mov rdx, qword ptr [r14+112]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+224]
adc rcx, rax
mov qword ptr [rsp+224], rcx
mov rcx, qword ptr [rsp+232]
adc rcx, r11
mov qword ptr [rsp+232], rcx
mov rdx, qword ptr [r14+120]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+240]
adc rcx, rax
mov qword ptr [rsp+240], rcx
mov rcx, qword ptr [rsp+248]
adc rcx, r11
mov qword ptr [rsp+248], rcx
mov rdx, qword ptr [r14+128]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+256]
adc rcx, rax
mov qword ptr [rsp+256], rcx
mov rcx, qword ptr [rsp+264]
adc rcx, r11
mov qword ptr [rsp+264], rcx
mov rdx, qword ptr [r14+136]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+272]
adc rcx, rax
mov qword ptr [rsp+272], rcx
mov rcx, qword ptr [rsp+280]
adc rcx, r11
mov qword ptr [rsp+280], rcx
mov rdx, qword ptr [r14+144]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+288]
adc rcx, rax
mov qword ptr [rsp+288], rcx
mov rcx, qword ptr [rsp+296]
adc rcx, r11
mov qword ptr [rsp+296], rcx
mov rdx, qword ptr [r14+152]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+304]
adc rcx, rax
mov qword ptr [rsp+304], rcx
mov rcx, qword ptr [rsp+312]
adc rcx, r11
mov qword ptr [rsp+312], rcx
mov rdx, qword ptr [r14+160]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+320]
adc rcx, rax
mov qword ptr [rsp+320], rcx
mov rcx, qword ptr [rsp+328]
adc rcx, r11
mov qword ptr [rsp+328], rcx
mov rdx, qword ptr [r14+168]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+336]
adc rcx, rax
mov qword ptr [rsp+336], rcx
mov rcx, qword ptr [rsp+344]
adc rcx, r11
mov qword ptr [rsp+344], rcx
mov rdx, qword ptr [r14+176]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+352]
adc rcx, rax
mov qword ptr [rsp+352], rcx
mov rcx, qword ptr [rsp+360]
adc rcx, r11
mov qword ptr [rsp+360], rcx
mov rdx, qword ptr [r14+184]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+368]
adc rcx, rax
mov qword ptr [rsp+368], rcx
mov rcx, qword ptr [rsp+376]
adc rcx, r11
mov qword ptr [rsp+376], rcx
mov rdx, qword ptr [r14+192]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+384]
adc rcx, rax
mov qword ptr [rsp+384], rcx
mov rcx, qword ptr [rsp+392]
adc rcx, r11
mov qword ptr [rsp+392], rcx
mov rdx, qword ptr [r14+200]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+400]
adc rcx, rax
mov qword ptr [rsp+400], rcx
mov rcx, qword ptr [rsp+408]
adc rcx, r11
mov qword ptr [rsp+408], rcx
mov rdx, qword ptr [r14+208]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+416]
adc rcx, rax
mov qword ptr [rsp+416], rcx
mov rcx, qword ptr [rsp+424]
adc rcx, r11
mov qword ptr [rsp+424], rcx
mov rdx, qword ptr [r14+216]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+432]
adc rcx, rax
mov qword ptr [rsp+432], rcx
mov rcx, qword ptr [rsp+440]
adc rcx, r11
mov qword ptr [rsp+440], rcx
mov rdx, qword ptr [r14+224]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+448]
adc rcx, rax
mov qword ptr [rsp+448], rcx
mov rcx, qword ptr [rsp+456]
adc rcx, r11
mov qword ptr [rsp+456], rcx
mov rdx, qword ptr [r14+232]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+464]
adc rcx, rax
mov qword ptr [rsp+464], rcx
mov rcx, qword ptr [rsp+472]
adc rcx, r11
mov qword ptr [rsp+472], rcx
mov rdx, qword ptr [r14+240]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+480]
adc rcx, rax
mov qword ptr [rsp+480], rcx
mov rcx, qword ptr [rsp+488]
adc rcx, r11
mov qword ptr [rsp+488], rcx
mov rdx, qword ptr [r14+248]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+496]
adc rcx, rax
mov qword ptr [rsp+496], rcx
mov rcx, qword ptr [rsp+504]
adc rcx, r11
mov qword ptr [rsp+504], rcx
adc qword ptr [rsp+512], 0
mov rbx, rsp
mov r8d, 32
.Lmyriad_sq32_redc:
mov rdx, qword ptr [rbx]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rbx+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rbx+8]
mov qword ptr [rbx+8], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rbx+16]
mov qword ptr [rbx+16], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rbx+24]
mov qword ptr [rbx+24], rax
mulx r11, rax, qword ptr [r12+32]
adox rax, r9
adcx rax, qword ptr [rbx+32]
mov qword ptr [rbx+32], rax
mulx r9, rax, qword ptr [r12+40]
adox rax, r11
adcx rax, qword ptr [rbx+40]
mov qword ptr [rbx+40], rax
mulx r11, rax, qword ptr [r12+48]
adox rax, r9
adcx rax, qword ptr [rbx+48]
mov qword ptr [rbx+48], rax
mulx r9, rax, qword ptr [r12+56]
adox rax, r11
adcx rax, qword ptr [rbx+56]
mov qword ptr [rbx+56], rax
mulx r11, rax, qword ptr [r12+64]
adox rax, r9
adcx rax, qword ptr [rbx+64]
mov qword ptr [rbx+64], rax
mulx r9, rax, qword ptr [r12+72]
adox rax, r11
adcx rax, qword ptr [rbx+72]
mov qword ptr [rbx+72], rax
mulx r11, rax, qword ptr [r12+80]
adox rax, r9
adcx rax, qword ptr [rbx+80]
mov qword ptr [rbx+80], rax
mulx r9, rax, qword ptr [r12+88]
adox rax, r11
adcx rax, qword ptr [rbx+88]
mov qword ptr [rbx+88], rax
mulx r11, rax, qword ptr [r12+96]
adox rax, r9
adcx rax, qword ptr [rbx+96]
mov qword ptr [rbx+96], rax
mulx r9, rax, qword ptr [r12+104]
adox rax, r11
adcx rax, qword ptr [rbx+104]
mov qword ptr [rbx+104], rax
mulx r11, rax, qword ptr [r12+112]
adox rax, r9
adcx rax, qword ptr [rbx+112]
mov qword ptr [rbx+112], rax
mulx r9, rax, qword ptr [r12+120]
adox rax, r11
adcx rax, qword ptr [rbx+120]
mov qword ptr [rbx+120], rax
mulx r11, rax, qword ptr [r12+128]
adox rax, r9
adcx rax, qword ptr [rbx+128]
mov qword ptr [rbx+128], rax
mulx r9, rax, qword ptr [r12+136]
adox rax, r11
adcx rax, qword ptr [rbx+136]
mov qword ptr [rbx+136], rax
mulx r11, rax, qword ptr [r12+144]
adox rax, r9
adcx rax, qword ptr [rbx+144]
mov qword ptr [rbx+144], rax
mulx r9, rax, qword ptr [r12+152]
adox rax, r11
adcx rax, qword ptr [rbx+152]
mov qword ptr [rbx+152], rax
mulx r11, rax, qword ptr [r12+160]
adox rax, r9
adcx rax, qword ptr [rbx+160]
mov qword ptr [rbx+160], rax
mulx r9, rax, qword ptr [r12+168]
adox rax, r11
adcx rax, qword ptr [rbx+168]
mov qword ptr [rbx+168], rax
mulx r11, rax, qword ptr [r12+176]
adox rax, r9
adcx rax, qword ptr [rbx+176]
mov qword ptr [rbx+176], rax
mulx r9, rax, qword ptr [r12+184]
adox rax, r11
adcx rax, qword ptr [rbx+184]
mov qword ptr [rbx+184], rax
mulx r11, rax, qword ptr [r12+192]
adox rax, r9
adcx rax, qword ptr [rbx+192]
mov qword ptr [rbx+192], rax
mulx r9, rax, qword ptr [r12+200]
adox rax, r11
adcx rax, qword ptr [rbx+200]
mov qword ptr [rbx+200], rax
mulx r11, rax, qword ptr [r12+208]
adox rax, r9
adcx rax, qword ptr [rbx+208]
mov qword ptr [rbx+208], rax
mulx r9, rax, qword ptr [r12+216]
adox rax, r11
adcx rax, qword ptr [rbx+216]
mov qword ptr [rbx+216], rax
mulx r11, rax, qword ptr [r12+224]
adox rax, r9
adcx rax, qword ptr [rbx+224]
mov qword ptr [rbx+224], rax
mulx r9, rax, qword ptr [r12+232]
adox rax, r11
adcx rax, qword ptr [rbx+232]
mov qword ptr [rbx+232], rax
mulx r11, rax, qword ptr [r12+240]
adox rax, r9
adcx rax, qword ptr [rbx+240]
mov qword ptr [rbx+240], rax
mulx r9, rax, qword ptr [r12+248]
adox rax, r11
adcx rax, qword ptr [rbx+248]
mov qword ptr [rbx+248], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
add qword ptr [rbx+256], rax
adc qword ptr [rbx+264], 0
jnc .Lmyriad_sq32_redc_next
lea rsi, [rbx+272]
.Lmyriad_sq32_redc_prop:
adc qword ptr [rsi], 0
jnc .Lmyriad_sq32_redc_next
lea rsi, [rsi+8]
jmp .Lmyriad_sq32_redc_prop
.Lmyriad_sq32_redc_next:
add rbx, 8
dec r8d
jnz .Lmyriad_sq32_redc
mov rax, qword ptr [rsp+512]
test rax, rax
jne .Lmyriad_sq32_sub
mov ecx, 31
.Lmyriad_sq32_cmp:
mov rax, qword ptr [rsp+256+rcx*8]
mov rdx, qword ptr [r12+rcx*8]
cmp rax, rdx
ja .Lmyriad_sq32_sub
jb .Lmyriad_sq32_done
dec ecx
jns .Lmyriad_sq32_cmp
.Lmyriad_sq32_sub:
clc
mov ecx, 32
lea rdi, [rsp+256]
mov rsi, r12
.Lmyriad_sq32_subloop:
mov rax, qword ptr [rdi]
sbb rax, qword ptr [rsi]
mov qword ptr [rdi], rax
lea rdi, [rdi+8]
lea rsi, [rsi+8]
dec ecx
jnz .Lmyriad_sq32_subloop
.Lmyriad_sq32_done:
xor ecx, ecx
lea rdi, [rsp+256]
.Lmyriad_sq32_copy:
mov rax, qword ptr [rdi+rcx*8]
mov qword ptr [r15+rcx*8], rax
inc rcx
cmp rcx, 32
jb .Lmyriad_sq32_copy
add rsp, 528
pop r15
pop r14
pop r13
pop r12
pop rsi
pop rdi
pop rbp
pop rbx
ret
.p2align 4
.weak myriad_montmul33u
myriad_montmul33u:
push rbx
push rbp
push rdi
push rsi
push r12
push r13
push r14
push r15
sub rsp, 280
mov rbp, qword ptr [rsp+384]
mov r12, rcx
mov r13, rdx
mov r14, r8
mov r15, r9
xor eax, eax
mov rdi, rsp
mov ecx, 35
rep stosq
xor r8d, r8d
.Lmyriad_m33_outer:
mov rdx, qword ptr [r14+r8*8]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r15+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mov qword ptr [rsp+0], rax
mulx r9, rax, qword ptr [r15+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+8], rax
mulx r11, rax, qword ptr [r15+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+16], rax
mulx r9, rax, qword ptr [r15+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mulx r11, rax, qword ptr [r15+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+32], rax
mulx r9, rax, qword ptr [r15+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r11, rax, qword ptr [r15+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r9, rax, qword ptr [r15+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mulx r11, rax, qword ptr [r15+64]
adox rax, r9
adcx rax, qword ptr [rsp+64]
mov qword ptr [rsp+64], rax
mulx r9, rax, qword ptr [r15+72]
adox rax, r11
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+72], rax
mulx r11, rax, qword ptr [r15+80]
adox rax, r9
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+80], rax
mulx r9, rax, qword ptr [r15+88]
adox rax, r11
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r11, rax, qword ptr [r15+96]
adox rax, r9
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mulx r9, rax, qword ptr [r15+104]
adox rax, r11
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r11, rax, qword ptr [r15+112]
adox rax, r9
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r9, rax, qword ptr [r15+120]
adox rax, r11
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r11, rax, qword ptr [r15+128]
adox rax, r9
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r9, rax, qword ptr [r15+136]
adox rax, r11
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r11, rax, qword ptr [r15+144]
adox rax, r9
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r9, rax, qword ptr [r15+152]
adox rax, r11
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r11, rax, qword ptr [r15+160]
adox rax, r9
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r9, rax, qword ptr [r15+168]
adox rax, r11
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r11, rax, qword ptr [r15+176]
adox rax, r9
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r9, rax, qword ptr [r15+184]
adox rax, r11
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r11, rax, qword ptr [r15+192]
adox rax, r9
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r9, rax, qword ptr [r15+200]
adox rax, r11
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r11, rax, qword ptr [r15+208]
adox rax, r9
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r9, rax, qword ptr [r15+216]
adox rax, r11
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r11, rax, qword ptr [r15+224]
adox rax, r9
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r9, rax, qword ptr [r15+232]
adox rax, r11
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r11, rax, qword ptr [r15+240]
adox rax, r9
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r9, rax, qword ptr [r15+248]
adox rax, r11
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r11, rax, qword ptr [r15+256]
adox rax, r9
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mov rax, r11
mov edx, 0
adcx rax, rdx
adox rax, rdx
add qword ptr [rsp+264], rax
adc qword ptr [rsp+272], 0
mov rdx, qword ptr [rsp]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rsp+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rsp+8]
mov qword ptr [rsp+0], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+16], rax
mulx r11, rax, qword ptr [r12+32]
adox rax, r9
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r12+40]
adox rax, r11
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+32], rax
mulx r11, rax, qword ptr [r12+48]
adox rax, r9
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r12+56]
adox rax, r11
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+48], rax
mulx r11, rax, qword ptr [r12+64]
adox rax, r9
adcx rax, qword ptr [rsp+64]
mov qword ptr [rsp+56], rax
mulx r9, rax, qword ptr [r12+72]
adox rax, r11
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+64], rax
mulx r11, rax, qword ptr [r12+80]
adox rax, r9
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r12+88]
adox rax, r11
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+80], rax
mulx r11, rax, qword ptr [r12+96]
adox rax, r9
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r12+104]
adox rax, r11
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r12+112]
adox rax, r9
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r12+120]
adox rax, r11
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r12+128]
adox rax, r9
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r12+136]
adox rax, r11
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r12+144]
adox rax, r9
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r12+152]
adox rax, r11
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r12+160]
adox rax, r9
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r12+168]
adox rax, r11
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r12+176]
adox rax, r9
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r12+184]
adox rax, r11
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r12+192]
adox rax, r9
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r12+200]
adox rax, r11
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r12+208]
adox rax, r9
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r12+216]
adox rax, r11
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r12+224]
adox rax, r9
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r12+232]
adox rax, r11
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r12+240]
adox rax, r9
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r12+248]
adox rax, r11
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r12+256]
adox rax, r9
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+248], rax
mov rax, r11
mov edx, 0
adcx rax, rdx
adox rax, rdx
mov rdx, qword ptr [rsp+264]
add rdx, rax
mov qword ptr [rsp+256], rdx
mov rdx, qword ptr [rsp+272]
adc rdx, 0
mov qword ptr [rsp+264], rdx
mov qword ptr [rsp+272], 0
inc r8
cmp r8, 33
jb .Lmyriad_m33_outer
mov rax, qword ptr [rsp+264]
test rax, rax
jne .Lmyriad_m33_sub
mov ecx, 32
.Lmyriad_m33_cmp:
mov rax, qword ptr [rsp+rcx*8]
mov rdx, qword ptr [r12+rcx*8]
cmp rax, rdx
ja .Lmyriad_m33_sub
jb .Lmyriad_m33_done
dec ecx
jns .Lmyriad_m33_cmp
.Lmyriad_m33_sub:
clc
mov ecx, 33
mov rdi, rsp
mov rsi, r12
.Lmyriad_m33_subloop:
mov rax, qword ptr [rdi]
sbb rax, qword ptr [rsi]
mov qword ptr [rdi], rax
lea rdi, [rdi+8]
lea rsi, [rsi+8]
dec ecx
jnz .Lmyriad_m33_subloop
.Lmyriad_m33_done:
xor ecx, ecx
.Lmyriad_m33_copy:
mov rax, qword ptr [rsp+rcx*8]
mov qword ptr [rbp+rcx*8], rax
inc rcx
cmp rcx, 33
jb .Lmyriad_m33_copy
add rsp, 280
pop r15
pop r14
pop r13
pop r12
pop rsi
pop rdi
pop rbp
pop rbx
ret
.p2align 4
.weak myriad_montsqr33u
myriad_montsqr33u:
push rbx
push rbp
push rdi
push rsi
push r12
push r13
push r14
push r15
sub rsp, 544
mov r12, rcx
mov r13, rdx
mov r14, r8
mov r15, r9
xor eax, eax
mov rdi, rsp
mov ecx, 68
rep stosq
xor edi, edi
mov rdx, qword ptr [r14+0]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+8]
adox rax, r9
adcx rax, rdi
mov qword ptr [rsp+8], rax
mulx r9, rax, qword ptr [r14+16]
adox rax, r11
adcx rax, qword ptr [rsp+16]
mov qword ptr [rsp+16], rax
mulx r11, rax, qword ptr [r14+24]
adox rax, r9
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r14+32]
adox rax, r11
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+32], rax
mulx r11, rax, qword ptr [r14+40]
adox rax, r9
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r14+48]
adox rax, r11
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r11, rax, qword ptr [r14+56]
adox rax, r9
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mulx r9, rax, qword ptr [r14+64]
adox rax, r11
adcx rax, qword ptr [rsp+64]
mov qword ptr [rsp+64], rax
mulx r11, rax, qword ptr [r14+72]
adox rax, r9
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r14+80]
adox rax, r11
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+80], rax
mulx r11, rax, qword ptr [r14+88]
adox rax, r9
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+96]
adox rax, r11
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+128]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+136]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+144]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+256]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+264], rax
mov rdx, qword ptr [r14+8]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+16]
adox rax, r9
adcx rax, qword ptr [rsp+24]
mov qword ptr [rsp+24], rax
mulx r9, rax, qword ptr [r14+24]
adox rax, r11
adcx rax, qword ptr [rsp+32]
mov qword ptr [rsp+32], rax
mulx r11, rax, qword ptr [r14+32]
adox rax, r9
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r14+40]
adox rax, r11
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r11, rax, qword ptr [r14+48]
adox rax, r9
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mulx r9, rax, qword ptr [r14+56]
adox rax, r11
adcx rax, qword ptr [rsp+64]
mov qword ptr [rsp+64], rax
mulx r11, rax, qword ptr [r14+64]
adox rax, r9
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r14+72]
adox rax, r11
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+80], rax
mulx r11, rax, qword ptr [r14+80]
adox rax, r9
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+88]
adox rax, r11
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r14+96]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+104]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+128]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+136]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+144]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+152]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+256]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+272], rax
mov rdx, qword ptr [r14+16]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+24]
adox rax, r9
adcx rax, qword ptr [rsp+40]
mov qword ptr [rsp+40], rax
mulx r9, rax, qword ptr [r14+32]
adox rax, r11
adcx rax, qword ptr [rsp+48]
mov qword ptr [rsp+48], rax
mulx r11, rax, qword ptr [r14+40]
adox rax, r9
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mulx r9, rax, qword ptr [r14+48]
adox rax, r11
adcx rax, qword ptr [rsp+64]
mov qword ptr [rsp+64], rax
mulx r11, rax, qword ptr [r14+56]
adox rax, r9
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r14+64]
adox rax, r11
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+80], rax
mulx r11, rax, qword ptr [r14+72]
adox rax, r9
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+80]
adox rax, r11
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r14+88]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+96]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+128]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+136]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+144]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+256]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+280], rax
mov rdx, qword ptr [r14+24]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+32]
adox rax, r9
adcx rax, qword ptr [rsp+56]
mov qword ptr [rsp+56], rax
mulx r9, rax, qword ptr [r14+40]
adox rax, r11
adcx rax, qword ptr [rsp+64]
mov qword ptr [rsp+64], rax
mulx r11, rax, qword ptr [r14+48]
adox rax, r9
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r14+56]
adox rax, r11
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+80], rax
mulx r11, rax, qword ptr [r14+64]
adox rax, r9
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+72]
adox rax, r11
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r14+80]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+88]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+96]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+104]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+128]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+136]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+144]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+152]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+256]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+288], rax
mov rdx, qword ptr [r14+32]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+40]
adox rax, r9
adcx rax, qword ptr [rsp+72]
mov qword ptr [rsp+72], rax
mulx r9, rax, qword ptr [r14+48]
adox rax, r11
adcx rax, qword ptr [rsp+80]
mov qword ptr [rsp+80], rax
mulx r11, rax, qword ptr [r14+56]
adox rax, r9
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+64]
adox rax, r11
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r14+72]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+80]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+88]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+96]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+128]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+136]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+144]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+256]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+296], rax
mov rdx, qword ptr [r14+40]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+48]
adox rax, r9
adcx rax, qword ptr [rsp+88]
mov qword ptr [rsp+88], rax
mulx r9, rax, qword ptr [r14+56]
adox rax, r11
adcx rax, qword ptr [rsp+96]
mov qword ptr [rsp+96], rax
mulx r11, rax, qword ptr [r14+64]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+72]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+80]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+88]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+96]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+104]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+128]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+136]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+144]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+152]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+256]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+304], rax
mov rdx, qword ptr [r14+48]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+56]
adox rax, r9
adcx rax, qword ptr [rsp+104]
mov qword ptr [rsp+104], rax
mulx r9, rax, qword ptr [r14+64]
adox rax, r11
adcx rax, qword ptr [rsp+112]
mov qword ptr [rsp+112], rax
mulx r11, rax, qword ptr [r14+72]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+80]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+88]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+96]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+128]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+136]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+144]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+256]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+312], rax
mov rdx, qword ptr [r14+56]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+64]
adox rax, r9
adcx rax, qword ptr [rsp+120]
mov qword ptr [rsp+120], rax
mulx r9, rax, qword ptr [r14+72]
adox rax, r11
adcx rax, qword ptr [rsp+128]
mov qword ptr [rsp+128], rax
mulx r11, rax, qword ptr [r14+80]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+88]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+96]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+104]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+128]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+136]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+144]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+152]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+256]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+320], rax
mov rdx, qword ptr [r14+64]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+72]
adox rax, r9
adcx rax, qword ptr [rsp+136]
mov qword ptr [rsp+136], rax
mulx r9, rax, qword ptr [r14+80]
adox rax, r11
adcx rax, qword ptr [rsp+144]
mov qword ptr [rsp+144], rax
mulx r11, rax, qword ptr [r14+88]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+96]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+128]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+136]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+144]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+256]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+328], rax
mov rdx, qword ptr [r14+72]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+80]
adox rax, r9
adcx rax, qword ptr [rsp+152]
mov qword ptr [rsp+152], rax
mulx r9, rax, qword ptr [r14+88]
adox rax, r11
adcx rax, qword ptr [rsp+160]
mov qword ptr [rsp+160], rax
mulx r11, rax, qword ptr [r14+96]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+104]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+128]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+136]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+144]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+152]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+256]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+336], rax
mov rdx, qword ptr [r14+80]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+88]
adox rax, r9
adcx rax, qword ptr [rsp+168]
mov qword ptr [rsp+168], rax
mulx r9, rax, qword ptr [r14+96]
adox rax, r11
adcx rax, qword ptr [rsp+176]
mov qword ptr [rsp+176], rax
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+128]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+136]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+144]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+256]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+344], rax
mov rdx, qword ptr [r14+88]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+96]
adox rax, r9
adcx rax, qword ptr [rsp+184]
mov qword ptr [rsp+184], rax
mulx r9, rax, qword ptr [r14+104]
adox rax, r11
adcx rax, qword ptr [rsp+192]
mov qword ptr [rsp+192], rax
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+128]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+136]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+144]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+152]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+256]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+352], rax
mov rdx, qword ptr [r14+96]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+104]
adox rax, r9
adcx rax, qword ptr [rsp+200]
mov qword ptr [rsp+200], rax
mulx r9, rax, qword ptr [r14+112]
adox rax, r11
adcx rax, qword ptr [rsp+208]
mov qword ptr [rsp+208], rax
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+128]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+136]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+144]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+256]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+360], rax
mov rdx, qword ptr [r14+104]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+112]
adox rax, r9
adcx rax, qword ptr [rsp+216]
mov qword ptr [rsp+216], rax
mulx r9, rax, qword ptr [r14+120]
adox rax, r11
adcx rax, qword ptr [rsp+224]
mov qword ptr [rsp+224], rax
mulx r11, rax, qword ptr [r14+128]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+136]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+144]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+152]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mulx r11, rax, qword ptr [r14+256]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+368], rax
mov rdx, qword ptr [r14+112]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+120]
adox rax, r9
adcx rax, qword ptr [rsp+232]
mov qword ptr [rsp+232], rax
mulx r9, rax, qword ptr [r14+128]
adox rax, r11
adcx rax, qword ptr [rsp+240]
mov qword ptr [rsp+240], rax
mulx r11, rax, qword ptr [r14+136]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+144]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mulx r9, rax, qword ptr [r14+256]
adox rax, r11
adcx rax, qword ptr [rsp+368]
mov qword ptr [rsp+368], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+376], rax
mov rdx, qword ptr [r14+120]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+128]
adox rax, r9
adcx rax, qword ptr [rsp+248]
mov qword ptr [rsp+248], rax
mulx r9, rax, qword ptr [r14+136]
adox rax, r11
adcx rax, qword ptr [rsp+256]
mov qword ptr [rsp+256], rax
mulx r11, rax, qword ptr [r14+144]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+152]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+368]
mov qword ptr [rsp+368], rax
mulx r11, rax, qword ptr [r14+256]
adox rax, r9
adcx rax, qword ptr [rsp+376]
mov qword ptr [rsp+376], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+384], rax
mov rdx, qword ptr [r14+128]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+136]
adox rax, r9
adcx rax, qword ptr [rsp+264]
mov qword ptr [rsp+264], rax
mulx r9, rax, qword ptr [r14+144]
adox rax, r11
adcx rax, qword ptr [rsp+272]
mov qword ptr [rsp+272], rax
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+368]
mov qword ptr [rsp+368], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+376]
mov qword ptr [rsp+376], rax
mulx r9, rax, qword ptr [r14+256]
adox rax, r11
adcx rax, qword ptr [rsp+384]
mov qword ptr [rsp+384], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+392], rax
mov rdx, qword ptr [r14+136]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+144]
adox rax, r9
adcx rax, qword ptr [rsp+280]
mov qword ptr [rsp+280], rax
mulx r9, rax, qword ptr [r14+152]
adox rax, r11
adcx rax, qword ptr [rsp+288]
mov qword ptr [rsp+288], rax
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+368]
mov qword ptr [rsp+368], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+376]
mov qword ptr [rsp+376], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+384]
mov qword ptr [rsp+384], rax
mulx r11, rax, qword ptr [r14+256]
adox rax, r9
adcx rax, qword ptr [rsp+392]
mov qword ptr [rsp+392], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+400], rax
mov rdx, qword ptr [r14+144]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+152]
adox rax, r9
adcx rax, qword ptr [rsp+296]
mov qword ptr [rsp+296], rax
mulx r9, rax, qword ptr [r14+160]
adox rax, r11
adcx rax, qword ptr [rsp+304]
mov qword ptr [rsp+304], rax
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+368]
mov qword ptr [rsp+368], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+376]
mov qword ptr [rsp+376], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+384]
mov qword ptr [rsp+384], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+392]
mov qword ptr [rsp+392], rax
mulx r9, rax, qword ptr [r14+256]
adox rax, r11
adcx rax, qword ptr [rsp+400]
mov qword ptr [rsp+400], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+408], rax
mov rdx, qword ptr [r14+152]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+160]
adox rax, r9
adcx rax, qword ptr [rsp+312]
mov qword ptr [rsp+312], rax
mulx r9, rax, qword ptr [r14+168]
adox rax, r11
adcx rax, qword ptr [rsp+320]
mov qword ptr [rsp+320], rax
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+368]
mov qword ptr [rsp+368], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+376]
mov qword ptr [rsp+376], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+384]
mov qword ptr [rsp+384], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+392]
mov qword ptr [rsp+392], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+400]
mov qword ptr [rsp+400], rax
mulx r11, rax, qword ptr [r14+256]
adox rax, r9
adcx rax, qword ptr [rsp+408]
mov qword ptr [rsp+408], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+416], rax
mov rdx, qword ptr [r14+160]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+168]
adox rax, r9
adcx rax, qword ptr [rsp+328]
mov qword ptr [rsp+328], rax
mulx r9, rax, qword ptr [r14+176]
adox rax, r11
adcx rax, qword ptr [rsp+336]
mov qword ptr [rsp+336], rax
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+368]
mov qword ptr [rsp+368], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+376]
mov qword ptr [rsp+376], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+384]
mov qword ptr [rsp+384], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+392]
mov qword ptr [rsp+392], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+400]
mov qword ptr [rsp+400], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+408]
mov qword ptr [rsp+408], rax
mulx r9, rax, qword ptr [r14+256]
adox rax, r11
adcx rax, qword ptr [rsp+416]
mov qword ptr [rsp+416], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+424], rax
mov rdx, qword ptr [r14+168]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+176]
adox rax, r9
adcx rax, qword ptr [rsp+344]
mov qword ptr [rsp+344], rax
mulx r9, rax, qword ptr [r14+184]
adox rax, r11
adcx rax, qword ptr [rsp+352]
mov qword ptr [rsp+352], rax
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+368]
mov qword ptr [rsp+368], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+376]
mov qword ptr [rsp+376], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+384]
mov qword ptr [rsp+384], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+392]
mov qword ptr [rsp+392], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+400]
mov qword ptr [rsp+400], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+408]
mov qword ptr [rsp+408], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+416]
mov qword ptr [rsp+416], rax
mulx r11, rax, qword ptr [r14+256]
adox rax, r9
adcx rax, qword ptr [rsp+424]
mov qword ptr [rsp+424], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+432], rax
mov rdx, qword ptr [r14+176]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+184]
adox rax, r9
adcx rax, qword ptr [rsp+360]
mov qword ptr [rsp+360], rax
mulx r9, rax, qword ptr [r14+192]
adox rax, r11
adcx rax, qword ptr [rsp+368]
mov qword ptr [rsp+368], rax
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+376]
mov qword ptr [rsp+376], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+384]
mov qword ptr [rsp+384], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+392]
mov qword ptr [rsp+392], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+400]
mov qword ptr [rsp+400], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+408]
mov qword ptr [rsp+408], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+416]
mov qword ptr [rsp+416], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+424]
mov qword ptr [rsp+424], rax
mulx r9, rax, qword ptr [r14+256]
adox rax, r11
adcx rax, qword ptr [rsp+432]
mov qword ptr [rsp+432], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+440], rax
mov rdx, qword ptr [r14+184]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+192]
adox rax, r9
adcx rax, qword ptr [rsp+376]
mov qword ptr [rsp+376], rax
mulx r9, rax, qword ptr [r14+200]
adox rax, r11
adcx rax, qword ptr [rsp+384]
mov qword ptr [rsp+384], rax
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+392]
mov qword ptr [rsp+392], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+400]
mov qword ptr [rsp+400], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+408]
mov qword ptr [rsp+408], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+416]
mov qword ptr [rsp+416], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+424]
mov qword ptr [rsp+424], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+432]
mov qword ptr [rsp+432], rax
mulx r11, rax, qword ptr [r14+256]
adox rax, r9
adcx rax, qword ptr [rsp+440]
mov qword ptr [rsp+440], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+448], rax
mov rdx, qword ptr [r14+192]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+200]
adox rax, r9
adcx rax, qword ptr [rsp+392]
mov qword ptr [rsp+392], rax
mulx r9, rax, qword ptr [r14+208]
adox rax, r11
adcx rax, qword ptr [rsp+400]
mov qword ptr [rsp+400], rax
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+408]
mov qword ptr [rsp+408], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+416]
mov qword ptr [rsp+416], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+424]
mov qword ptr [rsp+424], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+432]
mov qword ptr [rsp+432], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+440]
mov qword ptr [rsp+440], rax
mulx r9, rax, qword ptr [r14+256]
adox rax, r11
adcx rax, qword ptr [rsp+448]
mov qword ptr [rsp+448], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+456], rax
mov rdx, qword ptr [r14+200]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+208]
adox rax, r9
adcx rax, qword ptr [rsp+408]
mov qword ptr [rsp+408], rax
mulx r9, rax, qword ptr [r14+216]
adox rax, r11
adcx rax, qword ptr [rsp+416]
mov qword ptr [rsp+416], rax
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+424]
mov qword ptr [rsp+424], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+432]
mov qword ptr [rsp+432], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+440]
mov qword ptr [rsp+440], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+448]
mov qword ptr [rsp+448], rax
mulx r11, rax, qword ptr [r14+256]
adox rax, r9
adcx rax, qword ptr [rsp+456]
mov qword ptr [rsp+456], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+464], rax
mov rdx, qword ptr [r14+208]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+216]
adox rax, r9
adcx rax, qword ptr [rsp+424]
mov qword ptr [rsp+424], rax
mulx r9, rax, qword ptr [r14+224]
adox rax, r11
adcx rax, qword ptr [rsp+432]
mov qword ptr [rsp+432], rax
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+440]
mov qword ptr [rsp+440], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+448]
mov qword ptr [rsp+448], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+456]
mov qword ptr [rsp+456], rax
mulx r9, rax, qword ptr [r14+256]
adox rax, r11
adcx rax, qword ptr [rsp+464]
mov qword ptr [rsp+464], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+472], rax
mov rdx, qword ptr [r14+216]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+224]
adox rax, r9
adcx rax, qword ptr [rsp+440]
mov qword ptr [rsp+440], rax
mulx r9, rax, qword ptr [r14+232]
adox rax, r11
adcx rax, qword ptr [rsp+448]
mov qword ptr [rsp+448], rax
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+456]
mov qword ptr [rsp+456], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+464]
mov qword ptr [rsp+464], rax
mulx r11, rax, qword ptr [r14+256]
adox rax, r9
adcx rax, qword ptr [rsp+472]
mov qword ptr [rsp+472], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+480], rax
mov rdx, qword ptr [r14+224]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+232]
adox rax, r9
adcx rax, qword ptr [rsp+456]
mov qword ptr [rsp+456], rax
mulx r9, rax, qword ptr [r14+240]
adox rax, r11
adcx rax, qword ptr [rsp+464]
mov qword ptr [rsp+464], rax
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+472]
mov qword ptr [rsp+472], rax
mulx r9, rax, qword ptr [r14+256]
adox rax, r11
adcx rax, qword ptr [rsp+480]
mov qword ptr [rsp+480], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+488], rax
mov rdx, qword ptr [r14+232]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+240]
adox rax, r9
adcx rax, qword ptr [rsp+472]
mov qword ptr [rsp+472], rax
mulx r9, rax, qword ptr [r14+248]
adox rax, r11
adcx rax, qword ptr [rsp+480]
mov qword ptr [rsp+480], rax
mulx r11, rax, qword ptr [r14+256]
adox rax, r9
adcx rax, qword ptr [rsp+488]
mov qword ptr [rsp+488], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+496], rax
mov rdx, qword ptr [r14+240]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+248]
adox rax, r9
adcx rax, qword ptr [rsp+488]
mov qword ptr [rsp+488], rax
mulx r9, rax, qword ptr [r14+256]
adox rax, r11
adcx rax, qword ptr [rsp+496]
mov qword ptr [rsp+496], rax
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+504], rax
mov rdx, qword ptr [r14+248]
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r14+256]
adox rax, r9
adcx rax, qword ptr [rsp+504]
mov qword ptr [rsp+504], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+512], rax
mov rdx, qword ptr [r14+256]
xor eax, eax
xor r9d, r9d
mov rax, r9
adcx rax, rdi
adox rax, rdi
mov qword ptr [rsp+520], rax
clc
mov rax, qword ptr [rsp+0]
mov rbx, qword ptr [rsp+8]
mov rcx, qword ptr [rsp+16]
mov rdx, qword ptr [rsp+24]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+0], rax
mov qword ptr [rsp+8], rbx
mov qword ptr [rsp+16], rcx
mov qword ptr [rsp+24], rdx
mov rax, qword ptr [rsp+32]
mov rbx, qword ptr [rsp+40]
mov rcx, qword ptr [rsp+48]
mov rdx, qword ptr [rsp+56]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+32], rax
mov qword ptr [rsp+40], rbx
mov qword ptr [rsp+48], rcx
mov qword ptr [rsp+56], rdx
mov rax, qword ptr [rsp+64]
mov rbx, qword ptr [rsp+72]
mov rcx, qword ptr [rsp+80]
mov rdx, qword ptr [rsp+88]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+64], rax
mov qword ptr [rsp+72], rbx
mov qword ptr [rsp+80], rcx
mov qword ptr [rsp+88], rdx
mov rax, qword ptr [rsp+96]
mov rbx, qword ptr [rsp+104]
mov rcx, qword ptr [rsp+112]
mov rdx, qword ptr [rsp+120]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+96], rax
mov qword ptr [rsp+104], rbx
mov qword ptr [rsp+112], rcx
mov qword ptr [rsp+120], rdx
mov rax, qword ptr [rsp+128]
mov rbx, qword ptr [rsp+136]
mov rcx, qword ptr [rsp+144]
mov rdx, qword ptr [rsp+152]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+128], rax
mov qword ptr [rsp+136], rbx
mov qword ptr [rsp+144], rcx
mov qword ptr [rsp+152], rdx
mov rax, qword ptr [rsp+160]
mov rbx, qword ptr [rsp+168]
mov rcx, qword ptr [rsp+176]
mov rdx, qword ptr [rsp+184]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+160], rax
mov qword ptr [rsp+168], rbx
mov qword ptr [rsp+176], rcx
mov qword ptr [rsp+184], rdx
mov rax, qword ptr [rsp+192]
mov rbx, qword ptr [rsp+200]
mov rcx, qword ptr [rsp+208]
mov rdx, qword ptr [rsp+216]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+192], rax
mov qword ptr [rsp+200], rbx
mov qword ptr [rsp+208], rcx
mov qword ptr [rsp+216], rdx
mov rax, qword ptr [rsp+224]
mov rbx, qword ptr [rsp+232]
mov rcx, qword ptr [rsp+240]
mov rdx, qword ptr [rsp+248]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+224], rax
mov qword ptr [rsp+232], rbx
mov qword ptr [rsp+240], rcx
mov qword ptr [rsp+248], rdx
mov rax, qword ptr [rsp+256]
mov rbx, qword ptr [rsp+264]
mov rcx, qword ptr [rsp+272]
mov rdx, qword ptr [rsp+280]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+256], rax
mov qword ptr [rsp+264], rbx
mov qword ptr [rsp+272], rcx
mov qword ptr [rsp+280], rdx
mov rax, qword ptr [rsp+288]
mov rbx, qword ptr [rsp+296]
mov rcx, qword ptr [rsp+304]
mov rdx, qword ptr [rsp+312]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+288], rax
mov qword ptr [rsp+296], rbx
mov qword ptr [rsp+304], rcx
mov qword ptr [rsp+312], rdx
mov rax, qword ptr [rsp+320]
mov rbx, qword ptr [rsp+328]
mov rcx, qword ptr [rsp+336]
mov rdx, qword ptr [rsp+344]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+320], rax
mov qword ptr [rsp+328], rbx
mov qword ptr [rsp+336], rcx
mov qword ptr [rsp+344], rdx
mov rax, qword ptr [rsp+352]
mov rbx, qword ptr [rsp+360]
mov rcx, qword ptr [rsp+368]
mov rdx, qword ptr [rsp+376]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+352], rax
mov qword ptr [rsp+360], rbx
mov qword ptr [rsp+368], rcx
mov qword ptr [rsp+376], rdx
mov rax, qword ptr [rsp+384]
mov rbx, qword ptr [rsp+392]
mov rcx, qword ptr [rsp+400]
mov rdx, qword ptr [rsp+408]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+384], rax
mov qword ptr [rsp+392], rbx
mov qword ptr [rsp+400], rcx
mov qword ptr [rsp+408], rdx
mov rax, qword ptr [rsp+416]
mov rbx, qword ptr [rsp+424]
mov rcx, qword ptr [rsp+432]
mov rdx, qword ptr [rsp+440]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+416], rax
mov qword ptr [rsp+424], rbx
mov qword ptr [rsp+432], rcx
mov qword ptr [rsp+440], rdx
mov rax, qword ptr [rsp+448]
mov rbx, qword ptr [rsp+456]
mov rcx, qword ptr [rsp+464]
mov rdx, qword ptr [rsp+472]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+448], rax
mov qword ptr [rsp+456], rbx
mov qword ptr [rsp+464], rcx
mov qword ptr [rsp+472], rdx
mov rax, qword ptr [rsp+480]
mov rbx, qword ptr [rsp+488]
mov rcx, qword ptr [rsp+496]
mov rdx, qword ptr [rsp+504]
adc rax, rax
adc rbx, rbx
adc rcx, rcx
adc rdx, rdx
mov qword ptr [rsp+480], rax
mov qword ptr [rsp+488], rbx
mov qword ptr [rsp+496], rcx
mov qword ptr [rsp+504], rdx
mov rax, qword ptr [rsp+512]
mov rbx, qword ptr [rsp+520]
adc rax, rax
adc rbx, rbx
mov qword ptr [rsp+512], rax
mov qword ptr [rsp+520], rbx
adc qword ptr [rsp+528], 0
clc
mov rdx, qword ptr [r14+0]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+0]
adc rcx, rax
mov qword ptr [rsp+0], rcx
mov rcx, qword ptr [rsp+8]
adc rcx, r11
mov qword ptr [rsp+8], rcx
mov rdx, qword ptr [r14+8]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+16]
adc rcx, rax
mov qword ptr [rsp+16], rcx
mov rcx, qword ptr [rsp+24]
adc rcx, r11
mov qword ptr [rsp+24], rcx
mov rdx, qword ptr [r14+16]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+32]
adc rcx, rax
mov qword ptr [rsp+32], rcx
mov rcx, qword ptr [rsp+40]
adc rcx, r11
mov qword ptr [rsp+40], rcx
mov rdx, qword ptr [r14+24]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+48]
adc rcx, rax
mov qword ptr [rsp+48], rcx
mov rcx, qword ptr [rsp+56]
adc rcx, r11
mov qword ptr [rsp+56], rcx
mov rdx, qword ptr [r14+32]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+64]
adc rcx, rax
mov qword ptr [rsp+64], rcx
mov rcx, qword ptr [rsp+72]
adc rcx, r11
mov qword ptr [rsp+72], rcx
mov rdx, qword ptr [r14+40]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+80]
adc rcx, rax
mov qword ptr [rsp+80], rcx
mov rcx, qword ptr [rsp+88]
adc rcx, r11
mov qword ptr [rsp+88], rcx
mov rdx, qword ptr [r14+48]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+96]
adc rcx, rax
mov qword ptr [rsp+96], rcx
mov rcx, qword ptr [rsp+104]
adc rcx, r11
mov qword ptr [rsp+104], rcx
mov rdx, qword ptr [r14+56]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+112]
adc rcx, rax
mov qword ptr [rsp+112], rcx
mov rcx, qword ptr [rsp+120]
adc rcx, r11
mov qword ptr [rsp+120], rcx
mov rdx, qword ptr [r14+64]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+128]
adc rcx, rax
mov qword ptr [rsp+128], rcx
mov rcx, qword ptr [rsp+136]
adc rcx, r11
mov qword ptr [rsp+136], rcx
mov rdx, qword ptr [r14+72]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+144]
adc rcx, rax
mov qword ptr [rsp+144], rcx
mov rcx, qword ptr [rsp+152]
adc rcx, r11
mov qword ptr [rsp+152], rcx
mov rdx, qword ptr [r14+80]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+160]
adc rcx, rax
mov qword ptr [rsp+160], rcx
mov rcx, qword ptr [rsp+168]
adc rcx, r11
mov qword ptr [rsp+168], rcx
mov rdx, qword ptr [r14+88]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+176]
adc rcx, rax
mov qword ptr [rsp+176], rcx
mov rcx, qword ptr [rsp+184]
adc rcx, r11
mov qword ptr [rsp+184], rcx
mov rdx, qword ptr [r14+96]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+192]
adc rcx, rax
mov qword ptr [rsp+192], rcx
mov rcx, qword ptr [rsp+200]
adc rcx, r11
mov qword ptr [rsp+200], rcx
mov rdx, qword ptr [r14+104]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+208]
adc rcx, rax
mov qword ptr [rsp+208], rcx
mov rcx, qword ptr [rsp+216]
adc rcx, r11
mov qword ptr [rsp+216], rcx
mov rdx, qword ptr [r14+112]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+224]
adc rcx, rax
mov qword ptr [rsp+224], rcx
mov rcx, qword ptr [rsp+232]
adc rcx, r11
mov qword ptr [rsp+232], rcx
mov rdx, qword ptr [r14+120]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+240]
adc rcx, rax
mov qword ptr [rsp+240], rcx
mov rcx, qword ptr [rsp+248]
adc rcx, r11
mov qword ptr [rsp+248], rcx
mov rdx, qword ptr [r14+128]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+256]
adc rcx, rax
mov qword ptr [rsp+256], rcx
mov rcx, qword ptr [rsp+264]
adc rcx, r11
mov qword ptr [rsp+264], rcx
mov rdx, qword ptr [r14+136]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+272]
adc rcx, rax
mov qword ptr [rsp+272], rcx
mov rcx, qword ptr [rsp+280]
adc rcx, r11
mov qword ptr [rsp+280], rcx
mov rdx, qword ptr [r14+144]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+288]
adc rcx, rax
mov qword ptr [rsp+288], rcx
mov rcx, qword ptr [rsp+296]
adc rcx, r11
mov qword ptr [rsp+296], rcx
mov rdx, qword ptr [r14+152]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+304]
adc rcx, rax
mov qword ptr [rsp+304], rcx
mov rcx, qword ptr [rsp+312]
adc rcx, r11
mov qword ptr [rsp+312], rcx
mov rdx, qword ptr [r14+160]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+320]
adc rcx, rax
mov qword ptr [rsp+320], rcx
mov rcx, qword ptr [rsp+328]
adc rcx, r11
mov qword ptr [rsp+328], rcx
mov rdx, qword ptr [r14+168]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+336]
adc rcx, rax
mov qword ptr [rsp+336], rcx
mov rcx, qword ptr [rsp+344]
adc rcx, r11
mov qword ptr [rsp+344], rcx
mov rdx, qword ptr [r14+176]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+352]
adc rcx, rax
mov qword ptr [rsp+352], rcx
mov rcx, qword ptr [rsp+360]
adc rcx, r11
mov qword ptr [rsp+360], rcx
mov rdx, qword ptr [r14+184]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+368]
adc rcx, rax
mov qword ptr [rsp+368], rcx
mov rcx, qword ptr [rsp+376]
adc rcx, r11
mov qword ptr [rsp+376], rcx
mov rdx, qword ptr [r14+192]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+384]
adc rcx, rax
mov qword ptr [rsp+384], rcx
mov rcx, qword ptr [rsp+392]
adc rcx, r11
mov qword ptr [rsp+392], rcx
mov rdx, qword ptr [r14+200]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+400]
adc rcx, rax
mov qword ptr [rsp+400], rcx
mov rcx, qword ptr [rsp+408]
adc rcx, r11
mov qword ptr [rsp+408], rcx
mov rdx, qword ptr [r14+208]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+416]
adc rcx, rax
mov qword ptr [rsp+416], rcx
mov rcx, qword ptr [rsp+424]
adc rcx, r11
mov qword ptr [rsp+424], rcx
mov rdx, qword ptr [r14+216]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+432]
adc rcx, rax
mov qword ptr [rsp+432], rcx
mov rcx, qword ptr [rsp+440]
adc rcx, r11
mov qword ptr [rsp+440], rcx
mov rdx, qword ptr [r14+224]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+448]
adc rcx, rax
mov qword ptr [rsp+448], rcx
mov rcx, qword ptr [rsp+456]
adc rcx, r11
mov qword ptr [rsp+456], rcx
mov rdx, qword ptr [r14+232]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+464]
adc rcx, rax
mov qword ptr [rsp+464], rcx
mov rcx, qword ptr [rsp+472]
adc rcx, r11
mov qword ptr [rsp+472], rcx
mov rdx, qword ptr [r14+240]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+480]
adc rcx, rax
mov qword ptr [rsp+480], rcx
mov rcx, qword ptr [rsp+488]
adc rcx, r11
mov qword ptr [rsp+488], rcx
mov rdx, qword ptr [r14+248]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+496]
adc rcx, rax
mov qword ptr [rsp+496], rcx
mov rcx, qword ptr [rsp+504]
adc rcx, r11
mov qword ptr [rsp+504], rcx
mov rdx, qword ptr [r14+256]
mulx r11, rax, rdx
mov rcx, qword ptr [rsp+512]
adc rcx, rax
mov qword ptr [rsp+512], rcx
mov rcx, qword ptr [rsp+520]
adc rcx, r11
mov qword ptr [rsp+520], rcx
mov rbx, rsp
mov r8d, 33
.Lsq33_redc:
mov rdx, qword ptr [rbx]
imul rdx, r13
xor eax, eax
xor r9d, r9d
mulx r11, rax, qword ptr [r12+0]
adox rax, r9
adcx rax, qword ptr [rbx+0]
mulx r9, rax, qword ptr [r12+8]
adox rax, r11
adcx rax, qword ptr [rbx+8]
mov qword ptr [rbx+8], rax
mulx r11, rax, qword ptr [r12+16]
adox rax, r9
adcx rax, qword ptr [rbx+16]
mov qword ptr [rbx+16], rax
mulx r9, rax, qword ptr [r12+24]
adox rax, r11
adcx rax, qword ptr [rbx+24]
mov qword ptr [rbx+24], rax
mulx r11, rax, qword ptr [r12+32]
adox rax, r9
adcx rax, qword ptr [rbx+32]
mov qword ptr [rbx+32], rax
mulx r9, rax, qword ptr [r12+40]
adox rax, r11
adcx rax, qword ptr [rbx+40]
mov qword ptr [rbx+40], rax
mulx r11, rax, qword ptr [r12+48]
adox rax, r9
adcx rax, qword ptr [rbx+48]
mov qword ptr [rbx+48], rax
mulx r9, rax, qword ptr [r12+56]
adox rax, r11
adcx rax, qword ptr [rbx+56]
mov qword ptr [rbx+56], rax
mulx r11, rax, qword ptr [r12+64]
adox rax, r9
adcx rax, qword ptr [rbx+64]
mov qword ptr [rbx+64], rax
mulx r9, rax, qword ptr [r12+72]
adox rax, r11
adcx rax, qword ptr [rbx+72]
mov qword ptr [rbx+72], rax
mulx r11, rax, qword ptr [r12+80]
adox rax, r9
adcx rax, qword ptr [rbx+80]
mov qword ptr [rbx+80], rax
mulx r9, rax, qword ptr [r12+88]
adox rax, r11
adcx rax, qword ptr [rbx+88]
mov qword ptr [rbx+88], rax
mulx r11, rax, qword ptr [r12+96]
adox rax, r9
adcx rax, qword ptr [rbx+96]
mov qword ptr [rbx+96], rax
mulx r9, rax, qword ptr [r12+104]
adox rax, r11
adcx rax, qword ptr [rbx+104]
mov qword ptr [rbx+104], rax
mulx r11, rax, qword ptr [r12+112]
adox rax, r9
adcx rax, qword ptr [rbx+112]
mov qword ptr [rbx+112], rax
mulx r9, rax, qword ptr [r12+120]
adox rax, r11
adcx rax, qword ptr [rbx+120]
mov qword ptr [rbx+120], rax
mulx r11, rax, qword ptr [r12+128]
adox rax, r9
adcx rax, qword ptr [rbx+128]
mov qword ptr [rbx+128], rax
mulx r9, rax, qword ptr [r12+136]
adox rax, r11
adcx rax, qword ptr [rbx+136]
mov qword ptr [rbx+136], rax
mulx r11, rax, qword ptr [r12+144]
adox rax, r9
adcx rax, qword ptr [rbx+144]
mov qword ptr [rbx+144], rax
mulx r9, rax, qword ptr [r12+152]
adox rax, r11
adcx rax, qword ptr [rbx+152]
mov qword ptr [rbx+152], rax
mulx r11, rax, qword ptr [r12+160]
adox rax, r9
adcx rax, qword ptr [rbx+160]
mov qword ptr [rbx+160], rax
mulx r9, rax, qword ptr [r12+168]
adox rax, r11
adcx rax, qword ptr [rbx+168]
mov qword ptr [rbx+168], rax
mulx r11, rax, qword ptr [r12+176]
adox rax, r9
adcx rax, qword ptr [rbx+176]
mov qword ptr [rbx+176], rax
mulx r9, rax, qword ptr [r12+184]
adox rax, r11
adcx rax, qword ptr [rbx+184]
mov qword ptr [rbx+184], rax
mulx r11, rax, qword ptr [r12+192]
adox rax, r9
adcx rax, qword ptr [rbx+192]
mov qword ptr [rbx+192], rax
mulx r9, rax, qword ptr [r12+200]
adox rax, r11
adcx rax, qword ptr [rbx+200]
mov qword ptr [rbx+200], rax
mulx r11, rax, qword ptr [r12+208]
adox rax, r9
adcx rax, qword ptr [rbx+208]
mov qword ptr [rbx+208], rax
mulx r9, rax, qword ptr [r12+216]
adox rax, r11
adcx rax, qword ptr [rbx+216]
mov qword ptr [rbx+216], rax
mulx r11, rax, qword ptr [r12+224]
adox rax, r9
adcx rax, qword ptr [rbx+224]
mov qword ptr [rbx+224], rax
mulx r9, rax, qword ptr [r12+232]
adox rax, r11
adcx rax, qword ptr [rbx+232]
mov qword ptr [rbx+232], rax
mulx r11, rax, qword ptr [r12+240]
adox rax, r9
adcx rax, qword ptr [rbx+240]
mov qword ptr [rbx+240], rax
mulx r9, rax, qword ptr [r12+248]
adox rax, r11
adcx rax, qword ptr [rbx+248]
mov qword ptr [rbx+248], rax
mulx r11, rax, qword ptr [r12+256]
adox rax, r9
adcx rax, qword ptr [rbx+256]
mov qword ptr [rbx+256], rax
mov rax, r11
adcx rax, rdi
adox rax, rdi
add qword ptr [rbx+264], rax
adc qword ptr [rbx+272], 0
jnc .Lsq33_redc_next
lea rsi, [rbx+280]
.Lsq33_redc_prop:
adc qword ptr [rsi], 0
jnc .Lsq33_redc_next
lea rsi, [rsi+8]
jmp .Lsq33_redc_prop
.Lsq33_redc_next:
add rbx, 8
dec r8d
jnz .Lsq33_redc
mov rax, qword ptr [rsp+528]
test rax, rax
jne .Lsq33_sub
mov ecx, 32
.Lsq33_cmp:
mov rax, qword ptr [rsp+264+rcx*8]
mov rdx, qword ptr [r12+rcx*8]
cmp rax, rdx
ja .Lsq33_sub
jb .Lsq33_done
dec ecx
jns .Lsq33_cmp
.Lsq33_sub:
clc
mov ecx, 33
lea rdi, [rsp+264]
mov rsi, r12
.Lsq33_subloop:
mov rax, qword ptr [rdi]
sbb rax, qword ptr [rsi]
mov qword ptr [rdi], rax
lea rdi, [rdi+8]
lea rsi, [rsi+8]
dec ecx
jnz .Lsq33_subloop
.Lsq33_done:
xor ecx, ecx
.Lsq33_copy:
mov rax, qword ptr [rsp+264+rcx*8]
mov qword ptr [r15+rcx*8], rax
inc rcx
cmp rcx, 33
jb .Lsq33_copy
add rsp, 544
pop r15
pop r14
pop r13
pop r12
pop rsi
pop rdi
pop rbp
pop rbx
ret
.att_syntax prefix
)XM");
extern "C" void myriad_montmul4u(const u64 *mod, u64 n0, const u64 *a, const u64 *b, u64 *out);
extern "C" void myriad_montmul8u(const u64 *mod, u64 n0, const u64 *a, const u64 *b, u64 *out);
extern "C" void myriad_montmul32u(const u64 *mod, u64 n0, const u64 *a, const u64 *b, u64 *out);
extern "C" void myriad_montmul33u(const u64 *mod, u64 n0, const u64 *a, const u64 *b, u64 *out);
extern "C" void myriad_montsqr4u(const u64 *mod, u64 n0, const u64 *a, u64 *out);
extern "C" void myriad_montsqr8u(const u64 *mod, u64 n0, const u64 *a, u64 *out);
extern "C" void myriad_montsqr16u(const u64 *mod, u64 n0, const u64 *a, u64 *out);
extern "C" void myriad_montsqr32u(const u64 *mod, u64 n0, const u64 *a, u64 *out);
extern "C" void myriad_montsqr33u(const u64 *mod, u64 n0, const u64 *a, u64 *out);
#endif
// MYRIAD_NT_MONT_ASM_END














#endif
