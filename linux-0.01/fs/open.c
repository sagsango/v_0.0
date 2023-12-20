#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/types.h>
#include <utime.h>
#include <sys/stat.h>

#include <linux/sched.h>
#include <linux/tty.h>
#include <linux/kernel.h>
#include <asm/segment.h>
/*
 * Update the mtime, atime
 * for given file, give
 * by path
 */
int sys_utime(char * filename, struct utimbuf * times)
{
	struct m_inode * inode;
	long actime,modtime;

	if (!(inode=namei(filename))) // get inode from given path.
                                // name resolution happen here.
		return -ENOENT;
	if (times) {
    // if time is not null
    // then update that time
		actime = get_fs_long((unsigned long *) &times->actime);
		modtime = get_fs_long((unsigned long *) &times->modtime);
	} else
    // otherwise update current time
		actime = modtime = CURRENT_TIME;
	inode->i_atime = actime;
	inode->i_mtime = modtime;
	inode->i_dirt = 1;
	iput(inode);
	return 0;
}

/*
 * check user's permissions for a file
 * On success (all requested permissions granted, or mode is F_OK
 *       and the file exists), zero is returned
 * check man page open(2) for more detail
 */
int sys_access(const char * filename,int mode)
{
	struct m_inode * inode;
	int res;

	mode &= 0007;
	if (!(inode=namei(filename))) // get inode form give parth
                                // name resolution happen here
		return -EACCES;
	res = inode->i_mode & 0777; // init result
	iput(inode); // decrease refcount for inode
	if (!(current->euid && current->uid)) // if ower is everyone
		if (res & 0111) // if exicute pemission is for eveyone
                    // exicute = read + write + exicute
			res = 0777;
		else
			res = 0666; // otherwise its read write for all

  // If current useid or exicute id is
  // same as file user id or group id
  // then return permission for
  // the user id, only
	if (current->euid == inode->i_uid)
		res >>= 6;
	else if (current->egid == inode->i_gid)
		res >>= 6;

  // if read + write + exicute 
  // all permission are there
  // then return 0 ( means accessible )
	if ((res & 0007 & mode) == mode)
		return 0;
  // other wise retirn inaccessibale
	return -EACCES;
}

// change current working directory 
// for calling  process
// see man chdir(2)
int sys_chdir(const char * filename)
{
	struct m_inode * inode;

	if (!(inode = namei(filename)))
		return -ENOENT;
	if (!S_ISDIR(inode->i_mode)) {
		iput(inode);
		return -ENOTDIR;
	}
	iput(current->pwd);
	current->pwd = inode;
	return (0);
}

// chroot - change root directory of calling process
// see man chroot(2)
int sys_chroot(const char * filename)
{
	struct m_inode * inode;

	if (!(inode=namei(filename)))
		return -ENOENT;
	if (!S_ISDIR(inode->i_mode)) {
		iput(inode);
		return -ENOTDIR;
	}
	iput(current->root);
	current->root = inode;
	return (0);
}

// change permissions of a file
// calling process should have permission to change it
// see man chmod(2)
int sys_chmod(const char * filename,int mode)
{
	struct m_inode * inode;

	if (!(inode=namei(filename)))
		return -ENOENT;
	if (current->uid && current->euid)
		if (current->uid!=inode->i_uid && current->euid!=inode->i_uid) {
			iput(inode);
			return -EACCES;
		} else 
			mode = (mode & 0777) | (inode->i_mode & 07000);
	inode->i_mode = (mode & 07777) | (inode->i_mode & ~07777);
	inode->i_dirt = 1;
	iput(inode);
	return 0;
}

// change ownership of a file
// see man chown(2)
int sys_chown(const char * filename,int uid,int gid)
{
	struct m_inode * inode;

	if (!(inode=namei(filename)))
		return -ENOENT;
	if (current->uid && current->euid) {
		iput(inode);
		return -EACCES;
	}
	inode->i_uid=uid;
	inode->i_gid=gid;
	inode->i_dirt=1;
	iput(inode);
	return 0;
}



/*
 * open and possibly create a file
 * based on mode
 *
 * see man open(2)
 */
int sys_open(const char * filename,int flag,int mode)
{
	struct m_inode * inode;
	struct file * f;
	int i,fd;

	mode &= 0777 & ~current->umask;
	for(fd=0 ; fd<NR_OPEN ; fd++) // the first index which 
                                // is not pointing to 
                                // any filei in process
                                // file table.
		if (!current->filp[fd])
			break;
	if (fd>=NR_OPEN)
		return -EINVAL;
	current->close_on_exec &= ~(1<<fd);
	f=0+file_table;
	for (i=0 ; i<NR_FILE ; i++,f++) // first file struct which
                                  // is not being used by any
                                  // process on globale lavel
                                  // file table
		if (!f->f_count) break;
	if (i>=NR_FILE)
		return -EINVAL;
	(current->filp[fd]=f)->f_count++; // assign it to process
                                    // and increase ref count.
	if ((i=open_namei(filename,flag,mode,&inode))<0) { // get inode of file
                                                     // if inode is not there
                                                     // make one, if create mode is set
                                                     // free resources, in case of error
		current->filp[fd]=NULL;
		f->f_count=0;
		return i;
	}
// XXX:XXX  I dont know much about char divices.
/* ttys are somewhat special (ttyxx major==4, tty major==5) */
	if (S_ISCHR(inode->i_mode))
		if (MAJOR(inode->i_zone[0])==4) {
			if (current->leader && current->tty<0) {
				current->tty = MINOR(inode->i_zone[0]);
				tty_table[current->tty].pgrp = current->pgrp;
			}
		} else if (MAJOR(inode->i_zone[0])==5)
			if (current->tty<0) {
				iput(inode);
				current->filp[fd]=NULL;
				f->f_count=0;
				return -EPERM;
			}

  // update file metadata
  // with inode metadata
	f->f_mode = inode->i_mode;
	f->f_flags = flag;
	f->f_count = 1;
	f->f_inode = inode;
	f->f_pos = 0;
	return (fd);
}


/*
 * add in the mode of open to create
 * and call open
 */
int sys_creat(const char * pathname, int mode)
{
	return sys_open(pathname, O_CREAT | O_TRUNC, mode);
}


/*
 * make file pointer NULL in the fd, of process
 * decrease the refcount of file, in global file table
 * and decrease the refcount of inode, also
 */
int sys_close(unsigned int fd)
{	
	struct file * filp;

	if (fd >= NR_OPEN)
		return -EINVAL;
	current->close_on_exec &= ~(1<<fd);
	if (!(filp = current->filp[fd]))
		return -EINVAL;
	current->filp[fd] = NULL;
	if (filp->f_count == 0)
		panic("Close: file count is 0");
	if (--filp->f_count)
		return (0);
	iput(filp->f_inode);
	return (0);
}
