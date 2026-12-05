#include "page.h"

extern const Page kStocksPage;
extern const Page kCryptoPage;
extern const Page kSystemPage;

const Page *const kAllPages[] = {
    &kStocksPage,
    &kCryptoPage,
    &kSystemPage,
};

const int kAllPagesCount = sizeof(kAllPages) / sizeof(kAllPages[0]);
