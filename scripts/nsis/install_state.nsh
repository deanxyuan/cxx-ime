Function SnapshotPreviousState
    StrCmp $MultiVersionInstall "1" 0 snapshot_state_dir_ready
        StrCpy $StateInstallDir "$PreviousInstallDir"
    snapshot_state_dir_ready:
    StrCpy $OldInstallAvailable $ExistingInstall
    ${If} $MultiVersionInstall == 1
        StrCpy $OldInstallAvailable 1
    ${EndIf}
    StrCpy $OldTsfX64Present 0
    StrCpy $OldTsfX86Present 0
    StrCpy $OldTsfX64Registered 0
    StrCpy $OldTsfX86Registered 0
    StrCpy $OldTipX64Present 0
    StrCpy $OldTipX86Present 0
    StrCpy $OldUninstallPresent 0
    StrCpy $OldDisplayVersion ""
    StrCpy $OldRunPresent 0
    StrCpy $OldRunValue ""

    IfFileExists "$StateInstallDir\cxxime_tsf_x64.dll" 0 +2
        StrCpy $OldTsfX64Present 1
    IfFileExists "$StateInstallDir\cxxime_tsf_x86.dll" 0 +2
        StrCpy $OldTsfX86Present 1

    ${If} $OldTsfX64Present == 1
        SetRegView 64
        ClearErrors
        ReadRegStr $0 HKLM "${TSF_INPROC_KEY}" ""
        ${IfNot} ${Errors}
        ${AndIf} $0 == "$StateInstallDir\cxxime_tsf_x64.dll"
            StrCpy $OldTsfX64Registered 1
        ${EndIf}
    ${EndIf}
    ${If} $OldTsfX86Present == 1
        SetRegView 32
        ClearErrors
        ReadRegStr $0 HKLM "${TSF_INPROC_KEY}" ""
        ${IfNot} ${Errors}
        ${AndIf} $0 == "$StateInstallDir\cxxime_tsf_x86.dll"
            StrCpy $OldTsfX86Registered 1
        ${EndIf}
    ${EndIf}
    SetRegView 64
    Call QueryTipRegistration
    Pop $0
    StrCpy $OldTipX64Present $0
    SetRegView 32
    Call QueryTipRegistration
    Pop $0
    StrCpy $OldTipX86Present $0
    SetRegView 64
    ${If} $OldInstallAvailable == 0
        StrCpy $OldTipX64Present 0
        StrCpy $OldTipX86Present 0
    ${EndIf}

    ClearErrors
    ReadRegStr $OldDisplayVersion HKLM "${UNINSTALL_KEY}" "DisplayVersion"
    ${IfNot} ${Errors}
        StrCpy $OldUninstallPresent 1
    ${EndIf}
    ClearErrors
    ReadRegStr $OldRunValue HKLM "${RUN_KEY}" "CxxIMEServer"
    ${IfNot} ${Errors}
        StrCpy $OldRunPresent 1
    ${EndIf}
FunctionEnd

Function WriteTransactionState
    Delete "$StageDir\${TRANSACTION_TEMP}"
    ClearErrors
    FileOpen $0 "$StageDir\${TRANSACTION_TEMP}" w
    IfErrors transaction_state_write_failed
    FileWriteUTF16LE /BOM $0 "[transaction]$\r$\n"
    FileWriteUTF16LE $0 "format=4$\r$\n"
    FileWriteUTF16LE $0 "old_install_available=$OldInstallAvailable$\r$\n"
    FileWriteUTF16LE $0 "old_tsf_x64_present=$OldTsfX64Present$\r$\n"
    FileWriteUTF16LE $0 "old_tsf_x86_present=$OldTsfX86Present$\r$\n"
    FileWriteUTF16LE $0 "old_tsf_x64_registered=$OldTsfX64Registered$\r$\n"
    FileWriteUTF16LE $0 "old_tsf_x86_registered=$OldTsfX86Registered$\r$\n"
    FileWriteUTF16LE $0 "old_tip_x64_present=$OldTipX64Present$\r$\n"
    FileWriteUTF16LE $0 "old_tip_x86_present=$OldTipX86Present$\r$\n"
    FileWriteUTF16LE $0 "old_uninstall_present=$OldUninstallPresent$\r$\n"
    FileWriteUTF16LE $0 "old_display_version=$OldDisplayVersion$\r$\n"
    FileWriteUTF16LE $0 "old_run_present=$OldRunPresent$\r$\n"
    FileWriteUTF16LE $0 "old_run_value=$OldRunValue$\r$\n"
    FileWriteUTF16LE $0 "old_install_dir=$PreviousInstallDir$\r$\n"
    FileWriteUTF16LE $0 "server_was_running=$InitialServerWasRunning$\r$\n"
    IfErrors transaction_state_write_close_failed
    FileClose $0
    IfErrors transaction_state_write_failed
    IfFileExists "$StageDir\${TRANSACTION_TEMP}" transaction_state_commit \
        transaction_state_write_failed

    transaction_state_commit:
    System::Call 'kernel32::MoveFileExW(\
        w "$StageDir\${TRANSACTION_TEMP}", \
        w "$StageDir\${TRANSACTION_MARKER}", \
        i ${MOVEFILE_REPLACE_WRITE_THROUGH}) i .r0 ?e'
    Pop $1
    StrCmp $0 "0" transaction_state_commit_failed
    Push 1
    Return

    transaction_state_write_close_failed:
    FileClose $0
    transaction_state_write_failed:
    Delete "$StageDir\${TRANSACTION_TEMP}"
    StrCpy $FailureMessage "无法写入 CxxIME 安装事务。"
    Push 0
    Return

    transaction_state_commit_failed:
    Delete "$StageDir\${TRANSACTION_TEMP}"
    StrCpy $FailureMessage \
        "无法提交 CxxIME 安装事务（Win32 错误 $1）。"
    Push 0
FunctionEnd
