# tr140-storageservice

![Storage logo](doc/img/storage_overview.png)

## Introduction

`tr140-storageservice` is a plugin designed to manage storage services.

## Architecture

The global architecture consists of the `tr140-storage` plugin, which subscribes to the `tr181-usb` data model to receive notifications about the addition and removal of USB storage devices. It manages the storage service data model, handles the mounting of device partitions, and uses the `checkdisk` binary to check for errors on each mounted volume. The plugin implements the `mod-smb-amx` module that controls the SMB daemon and provides the appropriate configuration for file sharing according to data model configuration updates made by the user via the Web UI.

### Components

1. **tr140-storage Plugin**:
   - Subscribes to the `tr181-usb` data model.
   - Manages the insertion, update, or removal of storage data model objects upon receiving notifications about USB storage devices.
   - Handles the mounting and unmounting of device partitions by retrieving partition information using open-source tools such as `lsblk` and `ntfs-3g`.
   - Performs error checks on newly created LogicalVolumes using `checkdisk` and `diskdev_cmds`, then updates the object's status accordingly.

2. **mod-smb-amx Module**:
   - Controls the SMB daemon and generates the file-sharing configuration.
   - Configures SMB sharing for an entire volume or a specific folder within the volume.
   - Supports configuring SMB sharing for authenticated users, groups of users, or guest access.
   - Allows setting SMB sharing with either read-only or read/write permissions for the shared content.

### Workflow

1. **USB Device Notifications**:
   - Upon receiving add and remove notifications of USB storage devices from `tr181-usb`, the plugin manages the storage data model objects.
   - For each newly created PhysicalMedium, the plugin handles the mounting and unmounting of device partitions.

2. **Partition Management**:
   - Retrieves partition information and mounting using tools like `lsblk` and `ntfs-3g`.
   - For each newly created LogicalVolume, performs error checks using `checkdisk` and `diskdev_cmds`.

3. **Configuration Updates**:
   - When a user configuration is applied via the Web UI, the plugin sends the necessary settings to the `mod-smb-amx` module.
   - The `mod-smb-amx` module generates the file-sharing configuration and controls the `ksmbd/cifsd` daemon.

### Features

- **Mounting and Unmounting**:
  - Automatically mounts and unmounts device partitions using `mount`, `umount`, and `ntfs-3g`.
  - Uses `lsblk` to retrieve partition information.

- **Error Checking**:
  - Performs disk checks using `checkdisk` and `diskdev_cmds`.
  - Updates the status of LogicalVolumes based on the results of the disk checks.

- **SMB Configuration**:
  - Configures SMB sharing for volumes and folders.
  - Supports authenticated user access, group access, and guest access.
  - Allows setting read-only or read/write permissions for shared content.

- **FWController**:
  - By default, `mod-fw-amx` will be used to open/close firewall ports for the SMB protocol.

### Example

This is an example of an SMB configuration.

- **Data model configuration**:
  - The whole volume can be shared or a subdirectory (e.g., `/mnt/sda1`, `/mnt/sda1/videos`, ...).
    - `nas_folder = 'ubus-cli Device.Services.StorageService.1.LogicalVolume.1.MountPoint'`
  - Create a folder and the user access:
    - `ubus-cli Device.Services.StorageService.1.LogicalVolume.1.Folder.+`
    - `ubus-cli Device.Services.StorageService.1.LogicalVolume.1.Folder.1.UserAccess.+`
  - Set the share path:
    - `ubus-cli Device.Services.StorageService.1.LogicalVolume.1.Folder.1.Name=$nas_folder`
  - Set the user access (0 for guest and 2 for user list):
    - `ubus-cli Device.Services.StorageService.1.LogicalVolume.1.Folder.1.UserAccountAccess=2`
    - `ubus-cli Device.Services.StorageService.1.LogicalVolume.1.Folder.1.UserAccess.1.UserReference=Device.Services.StorageService.1.UserAccount.1.`
  - Set the access rights (7 for read/write and 4 for read-only):
    - `ubus-cli Device.Services.StorageService.1.LogicalVolume.1.Folder.1.UserAccess.1.Permissions=7`
  - Enable the share:
    - `ubus-cli Device.Services.StorageService.1.LogicalVolume.1.Folder.1.Enable=1`
    - `ubus-cli Device.Services.StorageService.1.LogicalVolume.1.Folder.1.UserAccess.1.Enable=1`

- **Generated SMB configuration**:
    ```bash
    $ cat /etc/ksmbd/ksmbd.conf 
    [global]
        netbios name = PRPLOS
        workgroup = WORKGROUP
        server min protocol = SMB2_02
        server string = PRPLOS Sharing Files
        interfaces = br-lan
        bind interfaces only = yes
        ipc timeout = 10
        deadtime = 15
        map to guest = bad user
    [KINGSTON]
        comment = Share KINGSTON directory
        path = /mnt/sda1
        browseable = yes
        follow symlinks = no
        encoding = iso8859-1
        valid users = prpluser
        read only = yes
        write list = prpluser
    ```

- **Check access to the share**:
    ```bash
    $ smbclient -L 192.168.1.1
    Password for [XXXX.LOCAL]:
    Sharename       Type      Comment
    ---------       ----      -------
    ipc$            IPC       IPC share
    kingston        Disk      Share KINGSTON directory
    SMB1 disabled -- no workgroup available

    $ smbclient \\\\192.168.1.1\\kingston -U prpluser
    Password for [WORKGROUP\prpluser]:
    Try "help" to get a list of possible commands.
    smb: \> ls
    .                                   D        0  Thu Jan  1 01:00:00 2024
    ..                                  D        0  Thu Jan  1 01:00:00 2024
    videos                              D        0  Wed Jan 10 11:16:20 2024
    ```

## Building, Installing, and Testing

### Docker Container

You can install all the necessary tools for testing and developing on your local machine or use a pre-configured environment. A pre-configured environment is available as a Docker container.

1. **Install Docker**:

    Docker must be installed on your system. Here are some links that could help you:

    - [Get Docker Engine - Community for Ubuntu](https://docs.docker.com/install/linux/docker-ce/ubuntu/)
    - [Get Docker Engine - Community for Debian](https://docs.docker.com/install/linux/docker-ce/debian/)
    - [Get Docker Engine - Community for Fedora](https://docs.docker.com/install/linux/docker-ce/fedora/)
    - [Get Docker Engine - Community for CentOS](https://docs.docker.com/install/linux/docker-ce/centos/)

    Make sure your user ID is added to the Docker group:

        sudo usermod -aG docker $USER

2. **Fetch the Container Image**:

    To get access to the pre-configured environment, pull the image and launch a container.

    Pull the image:

        docker pull registry.gitlab.com/soft.at.home/docker/oss-dbg:latest

    Before launching the container, create a directory that will be shared between your local machine and the container.

        mkdir -p ~/amx/libraries/

    Launch the container:

        docker run -ti -d \
            --name oss-dbg \
            --restart=always \
            --cap-add=SYS_PTRACE \
            --sysctl net.ipv6.conf.all.disable_ipv6=1 \
            -e "USER=$USER" \
            -e "UID=$(id -u)" \
            -e "GID=$(id -g)" \
            -v ~/amx:/home/$USER/amx \
            registry.gitlab.com/soft.at.home/docker/oss-dbg:latest

    The `-v` option bind mounts the local directory for the AMX project in the container, at the exact same place. The `-e` options create environment variables in the container. These variables are used to create a user name with the same user ID and group ID in the container as on your local host (user mapping).

    You can open as many terminals/consoles as you like:

        docker exec -ti --user $USER oss-dbg /bin/bash

### Building

#### Prerequisites

`tr140-storageservice` depends on the following libraries:

- libamxb
- libamxc
- libamxd
- libamxm
- libamxo
- libamxp
- libsahtrace
- libnetmodel
- mod-fw-amx
- libsysfs
- lsblk
- hfsfsck
- ksmbd-server
- ksmbd-utils

These libraries can be installed in the container:

    sudo apt-get install libamxb libamxc libamxd libamxm libamxo libamxp mod-sahtrace sah-lib-sahtrace-dev libnetmodel mod-fw-amx libsysfs lsblk ksmbd-server ksmbd-utils

#### Required Kernel Modules

Storage service requires a set of kernel modules to be available to support mounting/sharing different file systems. The most important are:

- CONFIG_EXT4_FS
- CONFIG_EXT3_FS
- CONFIG_FS_VFAT
- CONFIG_FS_FUSE
- CONFIG_FS_EXFAT
- CONFIG_HFS_FS
- CONFIG_HFSPLUS_FS
- CONFIG_NLS
- CONFIG_NLS_UTF8
- CONFIG_NLS_DEFAULT="iso8859-1"
- CONFIG_NLS_ISO8859_1
- CONFIG_NLS_CODEPAGE_437
- CONFIG_CRYPTO
- CONFIG_CRYPTO_MD4
- CONFIG_CRYPTO_MD5
- CONFIG_CRYPTO_HMAC
- CONFIG_CRYPTO_ECB
- CONFIG_CRYPTO_LIB_DES
- CONFIG_CRYPTO_SHA256
- CONFIG_CRYPTO_CMAC
- CONFIG_CRYPTO_SHA512
- CONFIG_CRYPTO_AEAD2
- CONFIG_CRYPTO_CCM
- CONFIG_CRYPTO_GCM
- CONFIG_ASN1
- CONFIG_OID_REGISTRY
- CONFIG_CRC32

#### Build tr140-storage

1. **Clone the Git Repository**:

    To build it, you need the source code. Open the directory created for the AMX project and clone this library in it (on your local machine).

        cd ~/amx/plugins/
        git clone git@gitlab.com:prpl-foundation/components/core/plugins/tr140-storageservice.git

2. **Build it**:

    ```bash
    cd ~/amx/plugins/tr140-storageservice
    make
    ```

### Installing

#### Using make target install

You can install your own compiled version easily in the container by running the install target.

    ```bash
    cd ~/amx/plugins/tr140-storageservice
    sudo make install
    ```

#### Using package

From within the container, you can create packages.

    ```bash
    cd ~/amx/plugins/tr140-storageservice
    make package
    ```

The packages generated are:

    ```bash
    ~/amx/plugins/tr140-storageservice/tr140-storageservice_<VERSION>.tar.gz
    ~/amx/plugins/tr140-storageservice/tr140-storageservice_<VERSION>.deb
    ```

You can copy these packages and extract/install them.

For Ubuntu or Debian distributions, use dpkg:

    ```bash
    sudo dpkg -i ~/amx/plugins/tr140-storageservice/tr140-storageservice_<VERSION>.deb
    ```

### Testing

#### Prerequisites

No extra components are needed for testing `tr140-storageservice`.

#### Run tests

You can run the tests by executing the following command:

    ```bash
    cd ~/amx/plugins/tr140-storageservice/test
    make
    ```

Or this command if you also want the coverage tests to run:

    ```bash
    cd ~/amx/plugins/tr140-storageservice/tests
    make run coverage
    ```

You can combine both commands:

    ```bash
    cd ~/amx/plugins/tr140-storageservice
    make test
    ```

#### Coverage reports

The coverage target will generate coverage reports using [gcov](https://gcc.gnu.org/onlinedocs/gcc/Gcov.html) and [gcovr](https://gcovr.com/en/stable/guide.html).

A summary for each C file is printed in your console after the tests are run. An HTML version of the coverage reports is also generated. These reports are available in the output directory of the compiler used. For example, when using native gcc, the output of `gcc -dumpmachine` is `x86_64-linux-gnu`, the HTML coverage reports can be found at `~/amx/plugins/tr140-storageservice/output/x86_64-linux-gnu/coverage/report`.

You can easily access the reports in your browser. In the container, start a python3 HTTP server in the background.

    ```bash
    cd ~/amx/
    python3 -m http.server 8080 &
    ```

Use the following URL to access the reports:

    ```bash
    http://<IP ADDRESS OF YOUR CONTAINER>:8080/plugins/tr140-storageservice/output/<MACHINE>/coverage/report
    ```

You can find the IP address of your container by using the `ip -br a` command in the container.

Example:

    ```bash
    USER@<CID>:~/amx/plugins/tr140-storageservice$ ip -br a
    lo              UNKNOWN        127.0.0.1/8
    eth0            UP             172.17.0.3/16
    ```

In this case, the IP address of the container is `172.17.0.3`. So the URL you should use is: `http://172.17.0.3:8080/plugins/tr140-storageservice/output/x86_64-linux-gnu/coverage/report/`

### Documentation

#### Prerequisites

To generate the documentation, [Doxygen](https://www.doxygen.nl) is required and already available in the container. In case you want to install this on your local machine:

    ```bash
    sudo apt-get install doxygen
    ```

#### Paths

The documentation is split into two parts, starting from the repository path:

    ```bash
    cd ~/amx/plugins/tr140-storageservice
    ```

Here, you can find:

- `README.md`: This file is used on GitLab and is the main page for the Doxygen documentation.
- `docs` directory: Contains the Doxygen settings, code examples, and additional pages used in Doxygen.

The code itself is documented in the appropriate header and source files.

#### Generate documentation

To generate the documentation, Doxygen needs to be installed. Alternatively, `amxo-cg` and `amxo-xml-to` packages can be installed to generate the documentation. You can generate the documentation by executing the following command:

    ```bash
    cd ~/amx/plugins/tr140-storageservice
    make doc
    ```

The full documentation is available in the `output` directory. You can easily access the documentation in your browser. As described in the coverage reports section, you can start an HTTP server in the container.

    ```bash
    cd ~/amx/
    python3 -m http.server 8080 &
    ```

Use the following URL to access the reports:

    ```bash
    http://<IP ADDRESS OF YOUR CONTAINER>:8080/plugins/tr140-storageservice/output/html/index.html
    ```

You can find the IP address of your container by using the `ip -br a` command in the container.

Example:

    ```bash
    USER@<CID>:~/amx/plugins/tr140-storageservice$ ip -br a
    lo              UNKNOWN        127.0.0.1/8
    eth0            UP             172.17.0.3/16
    ```

In this case, the IP address of the container is `172.17.0.3`. So the URL you should use is: `http://172.17.0.3:8080/plugins/tr140-storageservice/output/html/index.html`

Alternatively, you can open the documentation via command:

    ```bash
    xdg-open tr140-storageservice/output/html/index.html
    ```

