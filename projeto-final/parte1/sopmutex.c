#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/fs.h>
#include <linux/miscdevice.h>
#include <linux/spinlock.h>
#include <linux/wait.h>
#include <linux/sched.h>
#include <linux/compiler.h>
#include "sopmutex.h"

static DEFINE_SPINLOCK(trava_estado);          /* protege 'ocupado' e 'proprietario' */
static DECLARE_WAIT_QUEUE_HEAD(fila_espera);   /* tarefas bloqueadas no LOCK */
static bool ocupado;                           /* estado do mutex */
static struct task_struct *proprietario;       /* quem detem o mutex */

static int sop_lock(void)
{
	int ret;

	for (;;) {
		spin_lock(&trava_estado);

		if (!ocupado) {                 /* livre: adquire */
			WRITE_ONCE(ocupado, true);
			proprietario = current;
			spin_unlock(&trava_estado);
			return 0;
		}

		if (proprietario == current) {  /* ja e dono: deadlock */
			spin_unlock(&trava_estado);
			return -EDEADLK;
		}

		spin_unlock(&trava_estado);     /* NUNCA dormir com o spinlock */

		ret = wait_event_interruptible(fila_espera, !READ_ONCE(ocupado));
		if (ret)                        /* interrompida por sinal */
			return ret;             /* -ERESTARTSYS */
		/* acordou: volta ao laco e tenta de novo (outra tarefa pode ter ganho) */
	}
}

static int sop_unlock(void)
{
	spin_lock(&trava_estado);

	if (!READ_ONCE(ocupado) || proprietario != current) {
		spin_unlock(&trava_estado);
		return -EPERM;
	}

	proprietario = NULL;
	WRITE_ONCE(ocupado, false);
	spin_unlock(&trava_estado);

	wake_up_interruptible(&fila_espera);
	return 0;
}

static long sop_ioctl(struct file *f, unsigned int cmd, unsigned long arg)
{
	switch (cmd) {
	case SOP_MUTEX_LOCK:
		return sop_lock();
	case SOP_MUTEX_UNLOCK:
		return sop_unlock();
	default:
		return -ENOTTY;
	}
}

static const struct file_operations sop_fops = {
	.owner          = THIS_MODULE,
	.unlocked_ioctl = sop_ioctl,
};

static struct miscdevice sop_dev = {
	.minor = MISC_DYNAMIC_MINOR,
	.name  = "sopmutex",
	.fops  = &sop_fops,
	.mode  = 0666,
};

static int __init sop_init(void)
{
	int ret = misc_register(&sop_dev);

	if (ret)
		pr_err("sopmutex: falha em misc_register (%d)\n", ret);
	else
		pr_info("sopmutex: registrado em /dev/sopmutex (minor %d)\n",
			sop_dev.minor);
	return ret;
}

static void __exit sop_exit(void)
{
	misc_deregister(&sop_dev);
	pr_info("sopmutex: removido\n");
}

module_init(sop_init);
module_exit(sop_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Mutex no kernel via ioctl (SOP - IFSC)");
