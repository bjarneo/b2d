document.addEventListener('click', async (e) => {
  const button = (e.target as Element).closest<HTMLElement>('[data-copy]');
  if (!button) return;
  const label = button.querySelector<HTMLElement>('[data-copy-label]')!;
  const old = label.dataset.was ?? label.textContent!;
  label.dataset.was = old;
  try {
    await navigator.clipboard.writeText(button.dataset.copy!);
    label.textContent = 'Copied';
    button.setAttribute('data-done', '');
  } catch {
    label.textContent = 'Select it and copy';
  }
  setTimeout(() => {
    if (label.dataset.was) label.textContent = label.dataset.was;
    delete label.dataset.was;
    button.removeAttribute('data-done');
  }, 1400);
});
