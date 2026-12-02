// SPDX-License-Identifier: BSD-3-Clause

#include "ui/thumbnail_cache.h"
#include "ui/image_decoder.h"

#include <algorithm>
#include <string_view>

namespace nord::ui::thumbnails {

std::string fileUri(const std::string& absolutePath)
{
    std::string path = absolutePath;

#ifdef _WIN32
    std::replace(path.begin(), path.end(), '\\', '/');
#endif

    static constexpr char hex[] = "0123456789ABCDEF";

    std::string uri = "file://";

#ifdef _WIN32
    if (path.starts_with("//")) {
        uri = "file:";
    } else if (path.size() >= 2 && path[1] == ':') {
        uri += '/';
    }
#endif

    for (unsigned char c : path) {
        const bool plain =
            (c >= 'a' && c <= 'z')
            || (c >= 'A' && c <= 'Z')
            || (c >= '0' && c <= '9')
            || std::string_view("-._~!$&'()*+,;=:@/[]")
                .find(char(c)) != std::string_view::npos;

        if (plain) {
            uri += char(c);
        } else {
            uri += '%';
            uri += hex[c >> 4];
            uri += hex[c & 0xf];
        }
    }

    return uri;
}

sk_sp<SkImage> request(
    const std::string& path,
    int width,
    int height)
{
    if (path.empty() || width <= 0 || height <= 0)
        return nullptr;

    // Match the native thumbnail sizing policy.
    const int extent = std::max(width, height);

    int size = 1024;

    for (int candidate : {128, 256, 512, 1024}) {
        if (extent <= candidate) {
            size = candidate;
            break;
        }
    }

    ImageRequest request;
    request.path = path;
    request.width = size;
    request.height = size;
    request.scaling = ImageScaling::Fit;
    request.enlarge = true;
    request.autoTransform = true;

    // ImageView already caches decoded images in memory.
    // Persistent portable caching requires a private
    // platform-specific storage policy.
    return decodeImage(request).image;
}

} // namespace nord::ui::thumbnails
