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

/*
 * HelloWorld - example JetBackup 5 destination plugin.
 *
 * This example stores backups in a directory on the local server (option "path"), the same way the built-in
 * "Local" destination does. Every place that touches the storage is marked with:
 *
 *     // STORAGE: replace this with your storage API call
 *
 * To build a destination for a remote service (S3, Azure Blob, WebDAV, ...) keep the class layout, replace the
 * marked blocks with calls to your service's SDK/REST API, and adjust the options in setData()/getData()/
 * validateFields() together with media/view.htm.
 *
 * Paths: every $file/$directory argument JetBackup passes is relative to the destination root (it may or may not
 * start with "/"). Map it onto your storage with getRealPath().
 *
 * Class and file rules:
 *  - The namespace must be \JetBackup\Core\Destination\<id> and the class name must be <id> (id from config.ini).
 *  - Every other class in src/ must use the same namespace and live in a file named exactly like the class,
 *    case sensitive (for example class DirIterator in src/DirIterator.inc).
 *  - The class must extend \JetBackup\Core\Destination\DestinationWrapper. A class that only implements the
 *    Integration\Destination interface cannot be loaded ("Cannot assign ... to property ...$_destination").
 */
namespace JetBackup\Core\Destination\HelloWorld;

use JetBackup\Core\Data\ArrayData;
use JetBackup\Core\Destination\CopiedFileResult;
use JetBackup\Core\Destination\DestinationDedupData;
use JetBackup\Core\Destination\DestinationFile;
use JetBackup\Core\Destination\DestinationWrapper;
use JetBackup\Core\Destination\Integration\DestinationDirIterator;
use JetBackup\Core\Destination\Integration\DestinationDiskUsage;
use JetBackup\Core\Destination\Integration\DestinationFile as iDestinationFile;
use JetBackup\Core\Destination\Integration\DestinationSupportedFeatures;
use JetBackup\Core\Entities\Util;
use JetBackup\Core\Exception\ConnectionException;
use JetBackup\Core\Exception\IOException;
use JetBackup\Core\Exception\RegistrationException;
use JetBackup\Core\Exception\ValidationException;
use JetBackup\Core\Log\LogController;
use MongoDB\BSON\ObjectId;

defined( '__JETBACKUP__' ) or die( 'Restricted access' );

class HelloWorld extends DestinationWrapper {

	// Option keys. They must match the ng-model names used in media/view.htm (saveData.options.<key>).
	const string OPTION_PATH = 'path';

	private ArrayData $_options;

	/**
	 * Create the destination instance. JetBackup creates instances whenever it needs one (API calls, jobs,
	 * upload/delete threads) and then loads the saved options through setSerializedData() -> setData().
	 * Keep it cheap: do not connect to the storage here, do that in connect().
	 *
	 * @param LogController|null $logController The log of the running job (a default logger when null)
	 * @param string|null $destination_name The destination name the user set
	 * @param ObjectId|null $destination_id The destination id (null while a new destination is being created)
	 */
	public function __construct(LogController|null $logController=null, string|null $destination_name=null, ObjectId|null $destination_id=null) {
		parent::__construct($logController, $destination_name, $destination_id);
		$this->_options = new ArrayData();
	}

	/**
	 * List the option keys that hold secrets (passwords, API keys, tokens). JetBackup masks these keys in every
	 * API/GUI output, and when the GUI sends the mask back unchanged on modify, the stored value is kept.
	 * Return e.g. ['access_key', 'secret_key'] for a cloud destination; this example has no secret.
	 *
	 * @return string[] The option keys to protect
	 */
	public function protectedFields():array { return []; }

	/**
	 * Store the destination root path option, collapsing repeated slashes.
	 *
	 * @param string $path The root directory of the destination
	 *
	 * @return void
	 */
	private function _setPath(string $path):void {
		$this->_options->set(self::OPTION_PATH, preg_replace("#/+#", '/', $path));
	}

	/**
	 * Return the destination root path option.
	 *
	 * @return string The root directory of the destination ('' when not set)
	 */
	public function getPath():string { return preg_replace("#/+#", '/', (string) $this->_options->get(self::OPTION_PATH)); }

	/**
	 * Map a path relative to the destination root (as JetBackup passes it) to the real location on the storage.
	 * For a remote service this is usually the object key / remote path (e.g. prefix + path).
	 *
	 * @param string $path A path relative to the destination root
	 *
	 * @return string The full storage path
	 */
	public function getRealPath(string $path):string { return preg_replace("#/+#", '/', $this->getPath() . '/' . $path); }

	/**
	 * Validate the options the user entered. Called every time a destination is created or modified, before
	 * register() and connect(). Throw ValidationException with a readable message; it is shown to the user and
	 * nothing is saved.
	 *
	 * @return void
	 * @throws ValidationException When an option is missing or invalid
	 */
	public function validateFields():void {
		if(!$this->getPath()) throw new ValidationException("No path provided");
		if(!str_starts_with($this->getPath(), '/')) throw new ValidationException("Path must start with \"/\"");
		if(strlen($this->getPath()) <= 1) throw new ValidationException("Path must point to a directory and can't be only \"/\"");
		if(str_contains($this->getPath() . '/', '/../')) throw new ValidationException("Path can't contain \"..\"");
	}

	/**
	 * Open the connection to the storage and check that it is usable (login, bucket/container exists, ...).
	 * Called before jobs that use the destination, and on create/modify right after register().
	 * JetBackup retries it up to 3 times when it throws ConnectionException.
	 * When isReadOnly() is true, JetBackup only reads from the destination, so skip checks that need write
	 * access (for example a test upload, or Object Lock checks on a locked bucket).
	 *
	 * @return void
	 * @throws ConnectionException When the storage cannot be reached or the credentials are wrong
	 */
	public function connect():void {
		// STORAGE: replace this with your storage API call (authenticate, open the client, check the container)
		if(!is_dir($this->getPath())) throw new ConnectionException("The directory \"{$this->getPath()}\" does not exist");
	}

	/**
	 * Close the connection opened by connect() and free its resources. Do not throw from here.
	 *
	 * @return void
	 */
	public function disconnect():void {
		// STORAGE: replace this with your storage API call (close sockets/clients), or leave empty
	}

	/**
	 * Prepare the storage for this destination. Called on create and on every modify that changes the options,
	 * right before connect(). Create what the destination needs here, e.g. the root folder or bucket.
	 *
	 * @return void
	 * @throws RegistrationException When the storage cannot be prepared; the create/modify is reverted
	 */
	public function register():void {
		try { $this->createDir('/', true); }
		catch(IOException $e) { throw new RegistrationException($e->getMessage(), [], $e->getCode(), $e); }
	}

	/**
	 * Undo what register() did outside the stored backups, if anything (e.g. revoke a token). Called on the old
	 * options before a modify, when registration fails, and when the destination is deleted. Do NOT delete
	 * backup data here.
	 *
	 * @return void
	 */
	public function unregister():void {}

	/**
	 * Load options into the instance. JetBackup calls it with all saved options (through setSerializedData())
	 * and with the options sent to the manageDestination API. It is also called with only some keys (when a
	 * protected field is restored on modify), so set only the keys that are present.
	 *
	 * @param object $data The options object (keys as in getData())
	 *
	 * @return void
	 */
	public function setData(object $data):void {
		if(isset($data->{self::OPTION_PATH})) $this->_setPath((string) $data->{self::OPTION_PATH});
	}

	/**
	 * Return all options. JetBackup saves these options with the destination (through
	 * getSerializedData()) and returns them to the GUI/API with protectedFields() masked.
	 *
	 * @return array The options, keyed by option name
	 */
	public function getData():array {
		return $this->_options->getData();
	}

	/**
	 * Check if a directory exists on the storage. For object storage without real directories, return true
	 * when at least one object exists under the prefix.
	 *
	 * @param string $directory Directory path relative to the destination root
	 * @param string|null $data JetBackup does not pass a value here; keep the parameter for the interface
	 *
	 * @return bool True when the directory exists
	 * @throws IOException On a storage error (not for "not found")
	 */
	public function dirExists(string $directory, string|null $data=null):bool {
		// STORAGE: replace this with your storage API call
		return is_dir($this->getRealPath($directory));
	}

	/**
	 * Check if a file exists on the storage.
	 *
	 * @param string $file File path relative to the destination root
	 * @param string|null $data The data stored for this file (see copyFileToRemote()) when JetBackup cleans up
	 *                          backup files; otherwise null
	 *
	 * @return bool True when the file exists and is a regular file
	 * @throws IOException On a storage error (not for "not found")
	 */
	public function fileExists(string $file, string|null $data=null):bool {
		// STORAGE: replace this with your storage API call
		return is_file($this->getRealPath($file));
	}

	/**
	 * Create a directory. It must not fail when the directory already exists, and it can be called by many
	 * upload threads at the same time. Object storage without directories can simply return null.
	 *
	 * @param string $directory Directory path relative to the destination root
	 * @param bool $recursive Create missing parent directories too
	 * @param string|null $data JetBackup does not pass a value here; keep the parameter for the interface
	 *
	 * @return string|null JetBackup does not use the return value; return null
	 * @throws IOException When the directory cannot be created
	 */
	public function createDir(string $directory, bool $recursive=false, string|null $data=null):string|null {
		$path = $this->getRealPath($directory);

		// STORAGE: replace this with your storage API call
		if(is_dir($path)) return null;
		if(file_exists($path)) throw new IOException("Failed creating directory: $path. There is a file with the same name.");

		$this->getLogController()->logDebug("Create Directory: $path");

		// another thread may create the same directory at the same moment, so a failed mkdir() is an error only
		// when the directory still does not exist afterwards
		if(!@mkdir($path, 0700, $recursive) && !is_dir($path)) throw new IOException("Failed creating directory: $path");

		return null;
	}

	/**
	 * Delete a directory and everything in it. A directory that does not exist is not an error.
	 *
	 * @param string $directory Directory path relative to the destination root
	 * @param string|null $data JetBackup does not pass a value here; keep the parameter for the interface
	 *
	 * @return void
	 * @throws IOException When the directory cannot be deleted
	 */
	public function removeDir(string $directory, string|null $data=null):void {
		$this->getLogController()->logDebug("Remove Directory: " . $this->getRealPath($directory));
		if(!$this->dirExists($directory)) return;

		// STORAGE: replace this with your storage API call (delete every object under the prefix)
		Util::rm($this->getRealPath($directory));
	}

	/**
	 * Delete one file. A file that does not exist is not an error.
	 *
	 * @param string $file File path relative to the destination root
	 * @param string|null $data The data stored for this file (see copyFileToRemote()) when JetBackup cleans up
	 *                          backup files; otherwise null
	 *
	 * @return void
	 * @throws IOException When the file cannot be deleted
	 */
	public function removeFile(string $file, string|null $data=null):void {
		$this->getLogController()->logDebug("Remove File: " . $this->getRealPath($file));
		if(!$this->fileExists($file)) return;

		// STORAGE: replace this with your storage API call
		if(!@unlink($this->getRealPath($file))) throw new IOException("Failed removing file: " . $this->getRealPath($file));
	}

	/**
	 * Convert a stat() mode to one of the iDestinationFile::TYPE_* constants.
	 *
	 * @param int $mode The st_mode value from stat()
	 *
	 * @return int One of the iDestinationFile::TYPE_* constants
	 */
	private static function _getFileType(int $mode):int {
		return match ($mode & 0170000) {
			0100000 => iDestinationFile::TYPE_FILE,
			0120000 => iDestinationFile::TYPE_LINK,
			0040000 => iDestinationFile::TYPE_DIRECTORY,
			0060000 => iDestinationFile::TYPE_BLOCK,
			0020000 => iDestinationFile::TYPE_CHAR,
			0010000 => iDestinationFile::TYPE_FIFO,
			0140000 => iDestinationFile::TYPE_SOCKET,
			default => iDestinationFile::TYPE_UNKNOWN,
		};
	}

	/**
	 * Return the details of one file or directory. Not declared in the Integration\Destination interface, but
	 * JetBackup calls it on every destination, so it is required. Fill at least name, path, type,
	 * size and modify time.
	 *
	 * @param string $file File or directory path relative to the destination root
	 *
	 * @return iDestinationFile|null The details, or null when the path does not exist
	 */
	public function getFileStat(string $file):iDestinationFile|null {
		// STORAGE: replace this with your storage API call (HEAD object / get metadata)
		$path = $this->getRealPath($file);
		if(!file_exists($path)) return null;
		$stat = @stat($path);
		if($stat === false) return null;

		$item = new DestinationFile();
		$item->setName(basename($file));
		$item->setPath(dirname($file));
		$item->setModifyTime($stat['mtime']);
		$item->setSize($stat['size']);
		$item->setType(self::_getFileType($stat['mode']));

		return $item;
	}

	/**
	 * Download a file from the storage to a local path (restores, downloads, index/config reads, speed test).
	 * Overwrite $destination if it exists. Throw on any failure.
	 *
	 * @param string $source File path relative to the destination root
	 * @param string $destination Full local path to write to
	 * @param string|null $data The data stored for this file (see copyFileToRemote()) when JetBackup restores
	 *                          backup files; otherwise null
	 *
	 * @return void
	 * @throws IOException When the download fails
	 */
	public function copyFileToLocal(string $source, string $destination, string|null $data=null):void {
		// STORAGE: replace this with your storage API call (download/stream to $destination)
		if(!@copy($this->getRealPath($source), $destination))
			throw new IOException("Failed copying file \"$source\" to local");
	}

	/**
	 * Upload a local file to the storage, replacing any existing file with the same path. During a backup it runs
	 * in many threads at once, so it must be thread safe.
	 *
	 * Return a CopiedFileResult(data, lock_until, metadata):
	 *  - data: a string JetBackup stores in the snapshot index for this file and passes back as $data to
	 *    copyFileToLocal(), fileExists() and removeFile() (e.g. a remote file id). null when not needed.
	 *  - lock_until: the unix time the storage confirmed an Object Lock until; 0 when there is no Object Lock.
	 *  - metadata: raw metadata returned by the storage, optional.
	 *
	 * @param string $source Full local path of the file to upload
	 * @param string $destination File path relative to the destination root
	 * @param string|null $data The data JetBackup has stored for this file, if any
	 *
	 * @return CopiedFileResult The upload result
	 * @throws IOException When the upload fails
	 */
	public function copyFileToRemote(string $source, string $destination, string|null $data=null):CopiedFileResult {
		$this->createDir(dirname($destination), true);

		// STORAGE: replace this with your storage API call (upload $source to $destination)
		if(!@copy($source, $this->getRealPath($destination)))
			throw new IOException("Failed copying file \"$destination\" to remote");

		return new CopiedFileResult();
	}

	/**
	 * List the content of one directory (not recursive). The items must be returned sorted in ascending order
	 * (required by the Integration\Destination interface). A directory that does not exist gives an empty list.
	 *
	 * @param string $directory Directory path relative to the destination root
	 * @param string|null $data JetBackup does not pass a value here; keep the parameter for the interface
	 *
	 * @return DestinationDirIterator The iterator over the directory items
	 * @throws IOException On a storage error
	 */
	public function listDir(string $directory, string|null $data=null):DestinationDirIterator {
		return new DirIterator($this, $directory);
	}

	/**
	 * Return the storage size details. JetBackup saves it with the destination, shows it in the GUI, and before
	 * each backup compares usage/total against the "Free Disk Space Limit" option. Return null when the storage
	 * cannot report its size; the limit check is then skipped.
	 *
	 * @return DestinationDiskUsage|null The disk usage in bytes, or null when unknown
	 */
	public function getDiskInfo():DestinationDiskUsage|null {
		// STORAGE: replace this with your storage API call (quota/usage), or return null
		$total = @disk_total_space($this->getPath());
		$free = @disk_free_space($this->getPath());
		if($total === false || $free === false) return null;

		$usage = new \JetBackup\Core\Destination\DestinationDiskUsage();
		$usage->setTotalSpace((int) $total);
		$usage->setFreeSpace((int) $free);
		$usage->setUsageSpace((int) ($total - $free));
		return $usage;
	}

	/**
	 * Periodic maintenance (e.g. refresh an OAuth token). Called once an hour for every enabled destination;
	 * after it returns JetBackup saves the destination, so options changed here are kept. Exceptions are logged.
	 *
	 * @return void
	 */
	public function routineTasks():void {}

	/**
	 * Tell JetBackup whether the connection to this storage is only valid for a limited time (for example an
	 * OAuth access token). Destinations that return true cannot be used by "Server Backup (BMR)" jobs.
	 *
	 * @return bool True for a time-limited connection
	 */
	public function isTimeBasedConnection():bool { return false; }

	/**
	 * Return the repository details the deduplication engine (restic) uses for this destination. JetBackup appends
	 * "/<snapshot path>/data" to the repository, passes the environment variables to the restic process and adds
	 * the flags/params. Return null only when getDestinationSupportedFeatures() reports no deduplication support.
	 *
	 * Remote example: setRepository("s3:https://<endpoint>/<bucket>/<prefix>") plus
	 * addEnvVar('AWS_ACCESS_KEY_ID', ...) and addEnvVar('AWS_SECRET_ACCESS_KEY', ...).
	 *
	 * @return DestinationDedupData|null The repository details, or null when deduplication is not supported
	 */
	public function getDedupData():?DestinationDedupData {
		// STORAGE: replace this with the restic repository for your storage, or return null
		$data = new DestinationDedupData();
		$data->setRepository(rtrim($this->getRealPath('/'), '/'));
		return $data;
	}

	/**
	 * Tell JetBackup which optional features this destination supports.
	 *  - isDeduplicationSupported(): true only if getDedupData() returns a working restic repository.
	 *  - isObjectLockSupported(): true only if the storage enforces Object Lock (immutable backups), returns
	 *    lock_until in CopiedFileResult and overrides extendObjectLock(). When it returns false, JetBackup rejects
	 *    the "Object Lock" option for this destination.
	 *
	 * @return DestinationSupportedFeatures The supported features
	 */
	public function getDestinationSupportedFeatures():DestinationSupportedFeatures {
		return new class implements DestinationSupportedFeatures {

			/**
			 * Whether Deduplication backup jobs can use this destination.
			 *
			 * @return bool True when deduplication is supported
			 */
			public function isDeduplicationSupported():bool { return true; }

			/**
			 * Whether this destination supports Object Lock (immutable backups).
			 *
			 * @return bool True when Object Lock is supported
			 */
			public function isObjectLockSupported():bool { return false; }
		};
	}
}
