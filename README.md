This template targets the JetBackup version named by the git tag you are viewing. Use the tag that matches your installed JetBackup version.

# JetBackup 5 - Destination plugin template (HelloWorld)

A destination plugin adds a new storage type to JetBackup > Destinations. JetBackup uploads,
lists, downloads and deletes backup files through the plugin class.

This template is a working example: it stores backups in a directory on the local server
(option `path`), like the built-in "Local" destination. Every place that talks to the storage
is marked `STORAGE: replace this with your storage API call` in `src/HelloWorld.inc` and
`src/DirIterator.inc`. Replace those blocks with calls to your service (S3, Azure Blob,
WebDAV, ...) and change the option fields.

## Package layout

```
config.ini                       plugin metadata (required)
src/HelloWorld.inc               plugin class, file name = <id>.inc (required)
src/DirIterator.inc              helper class used by listDir()
src/Events/<Listener>_<method>   optional event scripts
media/view.htm                   GUI fields (required)
media/controller.js              GUI AngularJS controller (required)
media/*                          any other public files (images...)
lang/<code>.json                 GUI translations (optional)
scripts/install                  optional, runs on first install
scripts/update                   optional, runs on update
scripts/uninstall                optional, see "Lifecycle scripts"
```

The installer refuses the package if `config.ini`, `src/<id>.inc`, `media/view.htm` or
`media/controller.js` is missing.

PHP class rules:

* The main class is `\JetBackup\Core\Destination\<id>\<id>` in `src/<id>.inc`.
* Every other class in `src/` uses the namespace `JetBackup\Core\Destination\<id>` and lives
  in a file named exactly like the class (case sensitive), e.g. `DirIterator` in
  `src/DirIterator.inc`.

### Language files

Only files whose name matches `^[a-zA-Z0-9\-]+\.json$` are installed. `en.json` works;
`en_US.json` (the example in older versions of this README) is **skipped** because of the
underscore. Keys are the English text passed to `lang.t("...")` in `view.htm`, values are the
translation. JSON allows no comments.

## config.ini

JetBackup reads `config.ini` with its own INI parser (not PHP `parse_ini_file()`): lines
starting with `;` or `#` are comments, an unquoted value ends at the first `;` or `#` (quote
values that contain them), and `[sections]` are ignored.

| Key | Required | Rule |
|---|---|---|
| `id` | yes | `^[a-zA-Z]+[A-Za-z0-9]+$`. Must equal `src/<id>.inc`, the class name and the last namespace segment. |
| `name` | yes | shown as the destination type name |
| `description` | yes | |
| `version` | yes | the plugin's own version, `MAJOR.MINOR.PATCH` with an optional `-N` suffix (`^\d{1,7}\.\d{1,7}\.\d{1,7}(-\d+)?$`). Installing a lower version than the installed one is refused. |
| `author` | yes | |
| `type` | yes | `destination`, `notification`, `security` or `addon` - here `destination` |
| `min_version` | no | the lowest JetBackup version the plugin can be installed on, compared with PHP `version_compare()`. This template sets it to the JetBackup version of this tag. |
| `experimental` | no | if not empty, the type is labelled "Experimental" and the text is shown on the destination form |
| `menu_icon` | no | stored as the plugin icon; shown only for addon plugins |

## Build and install

The zip must have `config.ini` at its root (no top-level folder).

```bash
cd jetbackup5-plugin-destination
zip -r /usr/local/jetapps/tmp/jetbackup5/plugins/HelloWorld.zip config.ini src media lang scripts
jetbackup5api -F installPlugin -D "package_name=HelloWorld.zip&disabled=0"
```

* `installPlugin` with `package_name` takes the zip from
  `/usr/local/jetapps/tmp/jetbackup5/plugins/`. Only root can install plugins.
* A newly installed plugin is **disabled** unless you pass `disabled=0`. Enable it later with
  `jetbackup5api -F managePlugin -D "_id=<plugin id>&disabled=0"` (plugin ids are listed by
  `jetbackup5api -F listPlugins`).
* Only enabled destination plugins are offered as a destination type.
* Installing the same id again updates the plugin (runs `scripts/update`).
* Uninstall: `jetbackup5api -F uninstallPlugin -D "_id=<plugin id>"`.

## Class contract

The class must **extend `\JetBackup\Core\Destination\DestinationWrapper`**, which implements
`\JetBackup\Core\Destination\Integration\Destination`. There is no separate implementation object:
your class is the destination. JetBackup creates it with `new <id>($logController, $name, $id)`,
then loads the saved options with `setSerializedData()`. A class that only implements the
interface (as the 2024 template did) cannot be loaded and fails with
`Cannot assign ... to property ...$_destination`. Do not base new plugins on
`Integration\DestinationLegacy`: legacy destinations cannot be used by Deduplication or
"Server Backup (BMR)" backup jobs.

`DestinationWrapper` already provides `getName()`, `getId()`, `getLogController()`,
`setLogController()`, `setSerializedData()` / `getSerializedData()` (JSON of
`setData()` / `getData()`), `save()`, `load()`, `isAPI()`, `setImmutable()` / `isImmutable()`,
`setObjectLockDays()` / `getObjectLockDays()`, `setReadOnly()` / `isReadOnly()` and
`extendObjectLock()` (returns 0).

Methods the plugin implements (exact signatures and details are in the docblocks of
`src/HelloWorld.inc`):

| Method | Purpose / when JetBackup calls it |
|---|---|
| `__construct(?LogController, ?string $name, ?ObjectId $id)` | every time an instance is needed; call `parent::__construct()` |
| `protectedFields(): array` | option keys that hold secrets; masked in API/GUI output, kept on modify when the mask is sent back |
| `validateFields(): void` | on create/modify, before `register()`; throw `ValidationException` |
| `setData(object): void` / `getData(): array` | options in/out; `setData()` may receive only some keys |
| `register(): void` | on create and on every modify that changes options, before `connect()`; throw `RegistrationException` |
| `unregister(): void` | before a modify (with the old options), when registration fails, on delete |
| `connect(): void` / `disconnect(): void` | before jobs and on create/modify; a `ConnectionException` is retried up to 3 times |
| `dirExists`, `fileExists`, `createDir`, `removeDir`, `removeFile` | storage operations; paths are relative to the destination root |
| `copyFileToRemote(string $source, string $destination, ?string $data): CopiedFileResult` | upload; runs in many threads at once |
| `copyFileToLocal(string $source, string $destination, ?string $data): void` | download |
| `listDir(string $directory, ?string $data): DestinationDirIterator` | items sorted in **ascending** order |
| `getFileStat(string $file): ?Integration\DestinationFile` | **not in the interface but required**: JetBackup calls it on every destination |
| `getDiskInfo(): ?DestinationDiskUsage` | shown in the GUI and used by "Free Disk Space Limit" (null skips the check) |
| `routineTasks(): void` | once an hour for every enabled destination; the destination is saved afterwards |
| `isTimeBasedConnection(): bool` | true = cannot be used by "Server Backup (BMR)" jobs |
| `getDedupData(): ?DestinationDedupData` | restic repository for Deduplication jobs |
| `getDestinationSupportedFeatures(): DestinationSupportedFeatures` | `isDeduplicationSupported()`, `isObjectLockSupported()` |

Notes:

* **`CopiedFileResult(?string $data = null, int $lock_until = 0, array $metadata = [])`**:
  `data` is stored with the file in the backup index and passed back as `$data` to
  `copyFileToLocal()` on restore and to `fileExists()` / `removeFile()` when backup files are
  cleaned up (for example a remote file id). `lock_until` is the Object Lock time the storage
  confirmed, 0 without Object Lock.
* **`getDedupData()`**: JetBackup uses `<repository>/<snapshot path>/data` as the restic
  repository, passes `getEnvVars()` to restic and adds `getFlags()` / `getParams()`. A local
  path or a restic URL such as `s3:https://...` works. If your storage cannot host a restic
  repository, return `null` **and** make `isDeduplicationSupported()` return `false`, and do
  not assign the destination to Deduplication backup jobs.
* **Object Lock**: make `isObjectLockSupported()` return `true` only if the storage enforces
  Object Lock, `copyFileToRemote()` returns `lock_until`, and you override
  `extendObjectLock()` to return the new retain-until time (0 means failure). With `false`,
  JetBackup rejects the "Object Lock" option for the destination.
* JetBackup does not pass `$data` to `dirExists()`, `createDir()`, `removeDir()` and
  `listDir()`, and does not use the return value of `createDir()`.
* Validate every option in `validateFields()`, for example reject paths that contain `..`.
* **Read-only destinations**: an administrator can mark a destination as read-only. JetBackup
  then never assigns it to backup or clone jobs, and uses it only to read backups (for example
  to restore from a storage that is locked against writes). `isReadOnly()` returns this setting
  in `connect()`, so skip any check that needs write access when it is `true`. The template does
  not call `isReadOnly()`; if your plugin does, set `min_version` to the JetBackup version of this
  tag, because older versions do not have the method.
* **Option names**: only root can save a destination that has a non-empty option named
  `privatekey`. Use that name only for an option that holds the path of a key file on the
  server. An option value of the wrong type (for example a list where text is expected) is
  rejected with "Invalid data provided for field 'options'".

## GUI (media/)

On JetBackup > Destinations, when the user picks this destination type:

1. The GUI loads `media/controller.js` and registers only controllers named
   `destination<id>` or `destination<id>_<anything>` - here `destinationHelloWorld`.
2. It loads the translations of the `plugins-destination-<id>` namespace (`lang/<code>.json`).
3. It includes `media/view.htm` **inside** the core destination form. Do not add a form,
   title or Save button.
4. Bind fields to `saveData.options.<key>`; Save sends them to JetBackup as the destination
   options, which reach `setData()`.
5. `$scope.$emit('options', {disklimit, threads, object_lock})` shows or hides the core
   "Free Disk Space Limit", "Maximum Concurrent Threads" and "Object Lock" fields.

## Event scripts (src/Events)

An event script is an executable file named `<Listener>_<method>`, for example
`Backup_onStart`, `Backup_onEnd`, `Backup_onAccountStart`, `Backup_onAccountEnd`,
`Restore_onStart`, `Restore_onEnd`, `Destination_onCreate`, `Destination_onModify` or
`Destination_onDelete`. Names are case sensitive; files with other names are ignored. Scripts
run while the plugin is enabled, for every event of that kind (not only events related to this destination).

A non-zero exit code is an error; for `Backup_onStart` it **aborts the backup job**. See
`src/Events/Backup_onStart` for its arguments. Quote every argument you use and validate it
before passing it to other commands.

## Lifecycle scripts (scripts/)

| Script | When | Arguments |
|---|---|---|
| `install` | first install, after the plugin files are in place | `<new version>` |
| `update` | the same plugin id is already installed, after the new files are in place | `<new version> <old version>` |
| `uninstall` | intended for uninstall | `<installed version>` |

For `install` and `update`, a non-zero exit code fails the operation and stderr is shown as
the error. Do not rely on `scripts/uninstall` for required cleanup. Uninstalling the plugin
never deletes backup data on the storage.

## Migration from the 2024 template

* `class HelloWorld implements Destination` -> `class HelloWorld extends DestinationWrapper`
  (call `parent::__construct()`; `setSerializedData()` / `getSerializedData()` come from the
  wrapper).
* `copyFileToRemote()` returns `CopiedFileResult` (was `?string`). Return
  `new CopiedFileResult($fileId)` where you used to return the id.
* New required methods: `isTimeBasedConnection()`, `getDedupData()`,
  `getDestinationSupportedFeatures()`, and `getFileStat(string $file)` (typed parameter).
* `listDir()` takes `string $directory`.
* Removed `syncToLocal()` / `syncToRemote()`: they belong only to
  `Integration\DestinationLegacy`.
* Every method of the 2024 class had an empty body; methods with a return type threw a
  `TypeError` when called. All are implemented now.
* The GUI controller must be named `destination<id>` (the old `addonHelloWorld` is not used
  on the destination form). The old view had its own form and Save button; the view is now a
  fragment inside the core form.
* The event script `BackupEventListener_onStart` was never run; it is now `Backup_onStart`.
* `lang/en_US.json` is skipped by the installer; use `lang/en.json`.
* `min_version` now names the JetBackup version of this tag.
