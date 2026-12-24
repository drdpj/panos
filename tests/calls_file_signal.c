/* Makes the recorded calls of the procedures of File that signal errors, and of Wild. calls.h
   explains them. */
#include "calls.h"

/* Those with visitors are not recorded. Each only calls the one that returns errors. */
/* NOLINTNEXTLINE(readability-function-size): it is a table */
bool calls_file_signal(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_File_XLogon:
        File_XLogon(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_File_XLogoff:
        File_XLogoff(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_File_XSetWorkingDirectory:
        File_XSetWorkingDirectory(AT(a[0]), a[1]);
        break;
    case P_File_XGetWorkingDirectory:
        *result = File_XGetWorkingDirectory(AT(a[0]), a[1]);
        break;
    case P_File_XCreateFile:
        File_XCreateFile(AT(a[0]), a[1], a[2]);
        break;
    case P_File_XCreateDirectory:
        File_XCreateDirectory(AT(a[0]), a[1]);
        break;
    case P_File_XDeleteFile:
        File_XDeleteFile(AT(a[0]), a[1]);
        break;
    case P_File_XRenameFile:
        File_XRenameFile(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_File_XLoadFile:
        File_XLoadFile(AT(a[0]), a[1], a[2], a[3]);
        break;
    case P_File_XSaveFile:
        File_XSaveFile(AT(a[0]), a[1], a[2], a[3]);
        break;
    case P_File_XGetFileInformation:
        *result = File_XGetFileInformation(AT(a[0]), AT(a[1]), AT(a[2]), a[3]);
        break;
    case P_File_XSetFileInformation:
        *result = File_XSetFileInformation(AT(a[0]), a[1], AT(a[2]), AT(a[3]));
        break;
    case P_File_XSetDateStamp:
        File_XSetDateStamp(AT(a[0]), a[1], AT(a[2]));
        break;
    case P_File_XGetDateStamp:
        File_XGetDateStamp(AT(a[0]), AT(a[1]), a[2]);
        break;
    case P_File_XTouch:
        File_XTouch(AT(a[0]), a[1]);
        break;
    case P_File_XPhysicalFileName:
        *result = File_XPhysicalFileName(AT(a[0]), a[1], AT(a[2]), a[3], AT(a[4]), AT(a[5]), a[6]);
        break;
    case P_File_XStoreFileAddress:
        *result = File_XStoreFileAddress(AT(a[0]), AT(a[1]), a[2]);
        break;
    case P_File_XInitDirRead:
        *result = File_XInitDirRead(AT(a[0]), AT(a[1]), a[2], a[3], a[4], AT(a[5]), a[6]);
        break;
    case P_File_XGetDirEntry:
        *result = File_XGetDirEntry(AT(a[0]), a[1], AT(a[2]), a[3], a[4]);
        break;
    case P_File_XEndDirRead:
        File_XEndDirRead(a[0]);
        break;
    case P_File_XFileReplace:
        *result = File_XFileReplace(AT(a[0]), a[1], AT(a[2]), a[3], AT(a[4]), a[5], AT(a[6]), a[7]);
        break;
    default:
        return false;
    }
    return true;
}

/* Wild. */
/* NOLINTNEXTLINE(readability-function-size): it is a table */
bool calls_wild(const struct call *call, uint32_t *result)
{
    const uint32_t *a = call->arguments;

    switch (call->procedure) {
    case P_Wild_Match:
        *result = (uint32_t)Wild_Match(AT(a[0]), AT(a[1]), a[2], AT(a[3]), a[4]);
        break;
    case P_Wild_Replace:
        *result = (uint32_t)Wild_Replace(AT(a[0]), a[1], AT(a[2]), AT(a[3]), a[4], AT(a[5]), a[6],
                                         AT(a[7]), a[8]);
        break;
    case P_Wild_XMatch:
        *result = Wild_XMatch(AT(a[0]), a[1], AT(a[2]), a[3]);
        break;
    case P_Wild_XReplace:
        *result = Wild_XReplace(AT(a[0]), a[1], AT(a[2]), a[3], AT(a[4]), a[5], AT(a[6]), a[7]);
        break;
    default:
        return false;
    }
    return true;
}
