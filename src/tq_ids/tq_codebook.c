#include "tq_ids/tq_codebook.h"

int tq_codebook_size(int bit_width) {
    switch (bit_width) {
        case 3: return TQ_CODEBOOK_SIZE_3BIT;
        case 4: return TQ_CODEBOOK_SIZE_4BIT;
        case 8: return TQ_CODEBOOK_SIZE_8BIT;
        default: return 0;
    }
}
