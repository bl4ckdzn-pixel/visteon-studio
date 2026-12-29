/* Keep the ARM relocation tables contiguous for the 5532 LS glibc loader.
 * The default lld layout places .ARM.exidx in the middle of these tables. */
SECTIONS { .rel.plt : { *(.rel.plt) } } INSERT AFTER .rel.dyn;
