/* context_switch.S
 *
 * void context_switch(uint32_t *old_esp, uint32_t new_esp);
 *
 * 1. push the registers the C compiler expects us to keep (ebp, ebx, esi, edi)
 *    and EFLAGS onto the OLD process's stack
 * 2. save the old stack pointer into *old_esp
 * 3. load the NEW process's stack pointer
 * 4. pop the new process's registers and EFLAGS
 * 5. 'ret' pops the new process's return address: we are now running it
 */
.section .text
.global context_switch
context_switch:
    movl 4(%esp), %eax      /* eax = old_esp (where to save)  */
    movl 8(%esp), %edx      /* edx = new_esp (what to load)   */

    pushl %ebp
    pushl %ebx
    pushl %esi
    pushl %edi
    pushfl

    movl %esp, (%eax)       /* old process: save stack pointer */
    movl %edx, %esp         /* new process: load stack pointer */

    popfl
    popl %edi
    popl %esi
    popl %ebx
    popl %ebp
    ret
