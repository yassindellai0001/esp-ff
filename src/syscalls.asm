; Direct syscall stubs for x64 Windows.
; MASM syntax. Built by CMake via set_source_files_properties(... ASM_MASM).
;
; Each stub:
;   - moves the first argument (rcx) to r10 (syscall convention: r10 holds arg0)
;   - loads the pre-resolved SSN into eax
;   - executes 'syscall' (transitions to kernel, returns NTSTATUS in eax)
;   - returns (args 2, 3, 4 stay in rdx, r8, r9 — no shuffling needed)

OPTION CASEMAP:NONE

EXTERN g_ssn_NtReadVirtualMemory:DWORD
EXTERN g_ssn_NtOpenProcess:DWORD
EXTERN g_ssn_NtClose:DWORD
EXTERN g_ssn_NtDuplicateObject:DWORD
EXTERN g_ssn_NtSetInformationThread:DWORD
EXTERN g_ssn_NtQuerySystemInformation:DWORD

.CODE

PUBLIC NtReadVirtualMemoryStub
NtReadVirtualMemoryStub PROC
    mov r10, rcx
    mov eax, g_ssn_NtReadVirtualMemory
    syscall
    ret
NtReadVirtualMemoryStub ENDP

PUBLIC NtOpenProcessStub
NtOpenProcessStub PROC
    mov r10, rcx
    mov eax, g_ssn_NtOpenProcess
    syscall
    ret
NtOpenProcessStub ENDP

PUBLIC NtCloseStub
NtCloseStub PROC
    mov r10, rcx
    mov eax, g_ssn_NtClose
    syscall
    ret
NtCloseStub ENDP

PUBLIC NtDuplicateObjectStub
NtDuplicateObjectStub PROC
    mov r10, rcx
    mov eax, g_ssn_NtDuplicateObject
    syscall
    ret
NtDuplicateObjectStub ENDP

PUBLIC NtSetInformationThreadStub
NtSetInformationThreadStub PROC
    mov r10, rcx
    mov eax, g_ssn_NtSetInformationThread
    syscall
    ret
NtSetInformationThreadStub ENDP

PUBLIC NtQuerySystemInformationStub
NtQuerySystemInformationStub PROC
    mov r10, rcx
    mov eax, g_ssn_NtQuerySystemInformation
    syscall
    ret
NtQuerySystemInformationStub ENDP

END
