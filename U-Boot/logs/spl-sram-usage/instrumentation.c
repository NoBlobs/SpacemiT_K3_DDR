/* TEST ONLY: SRAM stack and early malloc() high-water marks */
#define K3_SRAM_PAINT	0xaa
static ulong k3_paint_lo, k3_paint_hi;

static void k3_sram_paint(void)
{
	ulong sp;

	asm volatile("mv %0, sp" : "=r"(sp));
	/* start.S: the stack is the top 1 << STACK_SIZE_SHIFT bytes */
	k3_paint_lo = CONFIG_SPL_STACK - (1UL << CONFIG_STACK_SIZE_SHIFT);
	k3_paint_hi = sp - 512;
	memset((void *)k3_paint_lo, K3_SRAM_PAINT, k3_paint_hi - k3_paint_lo);
}

static void k3_sram_report(const char *where)
{
	/* constants only: BSS is cleared again before board_init_r() */
	ulong top = CONFIG_SPL_STACK;
	ulong base = CONFIG_SPL_STACK - (1UL << CONFIG_STACK_SIZE_SHIFT);
	ulong low = base;

	while (low < top && *(u8 *)low == K3_SRAM_PAINT)
		low++;
	printf("SRAM-USAGE %s: stack %lu of %lu B (top %lx, low %lx), malloc_f %u of %u B (base %lx), gd %lx, bss end %lx\n",
	       where, top - low, top - base, top, low,
	       gd->malloc_ptr, gd->malloc_limit, gd->malloc_base, (ulong)gd,
	       (ulong)CONFIG_SPL_BSS_START_ADDR + CONFIG_SPL_BSS_MAX_SIZE);
}

void spl_perform_board_fixups(struct spl_image_info *spl_image)
{
	k3_sram_report("before jump");
