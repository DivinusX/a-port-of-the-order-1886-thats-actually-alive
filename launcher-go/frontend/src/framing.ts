/** WP-02B: the framing (aspect ratio) chip. Requested vs effective, restart-required shown
 * honestly — the Vert+ patch is baked into the prepared image and applies at the next launch. */
export type Framing = {
  requested: string; effective: string | null; restart_required: boolean;
};

export function framingLabel(value: string, t: (value: string) => string) {
  return value === '16:9' ? t('16:9 Vert+ (experimental)') : t('Original cinematic aspect');
}

export function framingChip(framing: Framing | undefined | null,
                            requested: string,
                            t: (value: string) => string) {
  const shown = framing?.requested ?? requested;
  if (framing?.effective && framing.restart_required) {
    return `${framingLabel(shown, t)} — ${t('applies after restart')}`;
  }
  return framingLabel(framing?.effective ?? shown, t);
}
