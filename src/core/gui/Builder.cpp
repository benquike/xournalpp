#include "Builder.h"

#include "util/StringUtils.h"
#include "util/gtk4_helper.h"

#include "GladeSearchpath.h"  // for GladeSearchpath
#include "filesystem.h"       // for path

Builder::Builder(GladeSearchpath* gladeSearchPath, const std::string& uiFile):
#if GTK_MAJOR_VERSION == 3
        builder(gtk_builder_new_from_file(char_cast(gladeSearchPath->findFile("", uiFile).u8string().c_str())),
                xoj::util::adopt)
#else
        builder(xoj_gtk4_builder_new_from_file(char_cast(gladeSearchPath->findFile("", uiFile).u8string().c_str())),
                xoj::util::adopt)
#endif
{
}
