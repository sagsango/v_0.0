#include <sys/stat.h>
#include <errno.h>
#include <sys/types.h>

#include <linux/kernel.h>
#include <linux/sched.h>
#include <asm/segment.h>

extern int rw_char(int rw,int dev, char * buf, int count);
extern int read_pipe(struct m_inode * inode, char * buf, int count);
extern int write_pipe(struct m_inode * inode, char * buf, int count);
extern int block_read(int dev, off_t * pos, char * buf, int count);
extern int block_write(int dev, off_t * pos, char * buf, int count);
extern int file_read(struct m_inode * inode, struct file * filp,
		char * buf, int count);
extern int file_write(struct m_inode * inode, struct file * filp,
		char * buf, int count);


/*
 * change the file offset
 * see man lseek(2)
 */
int sys_lseek(unsigned int fd,off_t offset, int origin)
{
	struct file * file;
	int tmp;

	if (fd >= NR_OPEN || !(file=current->filp[fd]) || !(file->f_inode)
	   || !IS_BLOCKDEV(MAJOR(file->f_inode->i_dev)))
		return -EBADF;
	if (file->f_inode->i_pipe)
		return -ESPIPE;
	switch (origin) {
		case 0: // from begining
			if (offset<0) return -EINVAL;
			file->f_pos=offset;
			break;
		case 1: // from current offset
			if (file->f_pos+offset<0) return -EINVAL;
			file->f_pos += offset;
			break;
		case 2: // from end
			if ((tmp=file->f_inode->i_size+offset) < 0)
				return -EINVAL;
			file->f_pos = tmp;
			break;
		default:
			return -EINVAL;
	}
	return file->f_pos;
}


/*
 *
 * Got file read,
 * But other types for read, why are they required and
 * what are uses.
 *
 * NOTE: directory read is also as file read
 */
int sys_read(unsigned int fd,char * buf,int count)
{
	struct file * file;
	struct m_inode * inode;

	if (fd>=NR_OPEN || count<0 || !(file=current->filp[fd]))
		return -EINVAL;
	if (!count)
		return 0;
	verify_area(buf,count);
	inode = file->f_inode; // get inode
                       
                      
                     
                         
                        
                         
                         
                         
                         
                         
	if (inode->i_pipe)
		return (file->f_mode&1)?read_pipe(inode,buf,count):-1; // see inode.c 
                                                           // to know, how
                                                           // inode allocation
                                                           // is diff than 
                                                           // normal file allocation
                                                           //
                                                           //
                                                           
                                                          
                                                         
	if (S_ISCHR(inode->i_mode))
		return rw_char(READ,inode->i_zone[0],buf,count); // ???? How to read char device
                                                     // 
                                                     //
                                                     //
                                                     // see tty_io.c
                                                     //
                                                     //
                                                     
                                                
                                                     
                                                     
                                                     
	if (S_ISBLK(inode->i_mode))
		return block_read(inode->i_zone[0],&file->f_pos,buf,count); // NOTE: In file, we
                                                                // read the blocks
                                                                // with the help of 
                                                                // file structure.
                                                                //
                                                                // But in the block
                                                                // device, we just
                                                                // read the raw blocks
                                                                // from device.
                                                                //
                                                                //
                                                                // block device's 
                                                                // inode.i_zone[0]=dev
                                                                //
                                                                // and 
                                                                // see block_dev.c
                                                                //
                                                                //
                                                                // for a device, only
                                                                // one inode allocate
                                                                // so we just number 
                                                                // the blocks, in 
                                                                // incremental and
                                                                // sequential order.
                                                                //
                                                                //
                                                                //
                                                                //
                                                                
                                                               
                                                               
                                                               
                                                               
	if (S_ISDIR(inode->i_mode) || S_ISREG(inode->i_mode)) {
		if (count+file->f_pos > inode->i_size)
			count = inode->i_size - file->f_pos;
		if (count<=0)
			return 0;
		return file_read(inode,file,buf,count); // read file
	}





	printk("(Read)inode->i_mode=%06o\n\r",inode->i_mode);
	return -EINVAL;
}


/*
 * file write is ok.
 * Other write ??
 */
int sys_write(unsigned int fd,char * buf,int count)
{
	struct file * file;
	struct m_inode * inode;
	
	if (fd>=NR_OPEN || count <0 || !(file=current->filp[fd]))
		return -EINVAL;
	if (!count)
		return 0;
	inode=file->f_inode;
	if (inode->i_pipe)
		return (file->f_mode&2)?write_pipe(inode,buf,count):-1;
	if (S_ISCHR(inode->i_mode))
		return rw_char(WRITE,inode->i_zone[0],buf,count);
	if (S_ISBLK(inode->i_mode))
		return block_write(inode->i_zone[0],&file->f_pos,buf,count);
	if (S_ISREG(inode->i_mode))
		return file_write(inode,file,buf,count);
	printk("(Write)inode->i_mode=%06o\n\r",inode->i_mode);
	return -EINVAL;
}
