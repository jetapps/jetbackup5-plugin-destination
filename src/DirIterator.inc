<?php
/*
*
* JetBackup @ package
* Created By Idan Ben-Ezra
*
* Copyrights @ JetApps
* https://www.jetapps.com
*
**/
namespace JetBackup\Core\Destination\HelloWorld;

use JetBackup\Core\Destination\DestinationFile;
use JetBackup\Core\Destination\Integration\DestinationDirIterator;
use JetBackup\Core\Destination\Integration\DestinationFile as iDestinationFile;

defined( '__JETBACKUP__' ) or die( 'Restricted access' );

/**
 * Iterator returned by HelloWorld::listDir(). JetBackup reads it with hasNext()/getNext() and can start over
 * with rewind(). Items must come in ascending order.
 *
 * For a remote storage, load one page of the listing from the API in rewind()/getNext() instead of scandir().
 */
class DirIterator implements DestinationDirIterator {

	const array FILE_TYPES = [
		'file'      => iDestinationFile::TYPE_FILE,
		'dir'       => iDestinationFile::TYPE_DIRECTORY,
		'link'      => iDestinationFile::TYPE_LINK,
		'block'     => iDestinationFile::TYPE_BLOCK,
		'fifo'      => iDestinationFile::TYPE_FIFO,
		'char'      => iDestinationFile::TYPE_CHAR,
		'socket'    => iDestinationFile::TYPE_SOCKET,
	];

	private HelloWorld $_destination;
	private string $_directory;
	private string $_real_directory;
	private array $_pointer = [];

	/**
	 * Prepare the listing of one directory. A directory that does not exist gives an empty list.
	 *
	 * @param HelloWorld $destination The destination instance (used to map paths)
	 * @param string $directory Directory path relative to the destination root
	 */
	public function __construct(HelloWorld $destination, string $directory) {
		$this->_destination = $destination;
		$this->_directory = $directory;
		$this->_real_directory = $destination->getRealPath($directory);
		$this->rewind();
	}

	/**
	 * Start the listing from the first item again.
	 *
	 * @return void
	 */
	public function rewind():void {
		$this->_pointer = [];
		if(!$this->_destination->dirExists($this->_directory)) return;

		// STORAGE: replace this with your storage API call (list the directory/prefix)
		// scandir() sorts in ascending order, as JetBackup requires
		$list = @scandir($this->_real_directory);
		if($list === false) return;
		$this->_pointer = array_values(array_diff($list, ['.', '..']));
	}

	/**
	 * Tell if there are more items to read.
	 *
	 * @return bool True when getNext() will return an item
	 */
	public function hasNext():bool { return sizeof($this->_pointer) > 0; }

	/**
	 * Return the next item of the listing, or null when the listing is done.
	 *
	 * @return iDestinationFile|null The next item
	 */
	public function getNext():iDestinationFile|null {
		if(!$this->hasNext()) return null;

		$filename = array_shift($this->_pointer);
		$path = $this->_real_directory . '/' . $filename;

		$filetype = @filetype($path);
		$type = $filetype !== false && isset(self::FILE_TYPES[$filetype]) ? self::FILE_TYPES[$filetype] : iDestinationFile::TYPE_UNKNOWN;

		$file = new DestinationFile();
		$file->setType($type);
		$file->setName($filename);
		// the path is relative to the destination root, like the $directory JetBackup asked for
		$file->setPath(substr($this->_real_directory, strlen($this->_destination->getRealPath('/'))));
		$file->setSize($type == iDestinationFile::TYPE_DIRECTORY ? 4096 : (int) @filesize($path));
		$file->setModifyTime((int) @filemtime($path));

		return $file;
	}
}
