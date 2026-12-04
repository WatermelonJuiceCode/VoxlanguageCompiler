#ifndef VOX_PATH_FOR_H
#define VOX_PATH_FOR_H

#include "vox_runtime.h"

// 返回当前平台的分隔符："\\" (Windows) 或 "/" (Unix)
inline vox::String vox_path_separator() {
#ifdef _WIN32
    return vox::String("\\");
#else
    return vox::String("/");
#endif
}

#endif