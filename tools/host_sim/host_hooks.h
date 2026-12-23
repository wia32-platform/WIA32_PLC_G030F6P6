/* Included (-include) into every VM source by the host simulator scripts:
 * PORT_WDG_FEED() is called once per VM_Run() loop iteration, the simulator uses it as a "step" hook. */
#ifndef HOST_HOOKS_H
#define HOST_HOOKS_H
void host_step(void);
#endif
