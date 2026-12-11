// Minimal executable-side caller for the shared-library PPC PIC regression.
void pp_pic_run_dispatch(void);

int main() {
  pp_pic_run_dispatch();
  return 0;
}
