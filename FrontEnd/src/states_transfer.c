#include "states_transfer.h"

size_t cobsGiaiMa(const uint8_t *dauVao, size_t doDai, uint8_t *dauRa) {
    size_t viTriDoc = 0;
    size_t viTriGhi = 0;

    while (viTriDoc < doDai) {
        uint8_t ma = dauVao[viTriDoc];
        if (ma == 0 || viTriDoc + ma > doDai + 1) {
            return 0;
        }
        viTriDoc++;

        for (uint8_t i = 1; i < ma; i++) {
            dauRa[viTriGhi++] = dauVao[viTriDoc++];
        }
        if (ma < 0xFF && viTriDoc < doDai) {
            dauRa[viTriGhi++] = 0;
        }
    }
    return viTriGhi;
}
