# Corresponding sources of the LGPL libraries in RESONANT-Linux-x86_64-0.2.0.zip

The ZIP (SHA-256 `fdba6f7fd989ea08d4a693b9e35084104dce00e42d3e11b1e15b05697ae110f5`) carries the libraries below as separate, unmodified shared
libraries built by Ubuntu. These are the source packages they were built from, as Ubuntu's archive
publishes them (https://launchpad.net/ubuntu): each `.dsc` names the upstream archive and Ubuntu's changes,
and `dpkg-source -x <file>.dsc` unpacks the source that was built. Every file was checked against its `.dsc`
(size and SHA-256). 18 source packages, 63 files, 100.2 MB;
`SHA256SUMS` lists them.

| Library | Licence | In the ZIP (Ubuntu package and version) | Source package | Version | Files |
|---|---|---|---|---|---|
| GLib | LGPL-2.1-or-later | libglib2.0-0t64 2.80.0-6ubuntu3.10 | glib2.0 | 2.80.0-6ubuntu3.10 | glib2.0_2.80.0-6ubuntu3.10.dsc, glib2.0_2.80.0.orig-unicode-data.tar.xz, glib2.0_2.80.0.orig.tar.xz, glib2.0_2.80.0-6ubuntu3.10.debian.tar.xz |
| GMP | LGPL-3.0-or-later | libgmp10 2:6.3.0+dfsg-2ubuntu6.1 | gmp | 2:6.3.0+dfsg-2ubuntu6.1 | gmp_6.3.0+dfsg-2ubuntu6.1.dsc, gmp_6.3.0+dfsg.orig.tar.xz, gmp_6.3.0+dfsg-2ubuntu6.1.debian.tar.xz |
| GnuTLS | LGPL-2.1-or-later | libgnutls30t64 3.8.3-1.1ubuntu3.6 | gnutls28 | 3.8.3-1.1ubuntu3.6 | gnutls28_3.8.3-1.1ubuntu3.6.dsc, gnutls28_3.8.3.orig.tar.xz, gnutls28_3.8.3.orig.tar.xz.asc, gnutls28_3.8.3-1.1ubuntu3.6.debian.tar.xz |
| Graphite2 | LGPL-2.1-or-later | libgraphite2-3 1.3.14-2ubuntu0.24.04.1 | graphite2 | 1.3.14-2ubuntu0.24.04.1 | graphite2_1.3.14-2ubuntu0.24.04.1.dsc, graphite2_1.3.14.orig.tar.gz, graphite2_1.3.14-2ubuntu0.24.04.1.debian.tar.xz |
| keyutils library | LGPL-2.1-or-later | libkeyutils1 1.6.3-3build1 | keyutils | 1.6.3-3build1 | keyutils_1.6.3-3build1.dsc, keyutils_1.6.3.orig.tar.gz, keyutils_1.6.3-3build1.debian.tar.xz |
| Libgcrypt | LGPL-2.1-or-later | libgcrypt20 1.10.3-2ubuntu0.2 | libgcrypt20 | 1.10.3-2ubuntu0.2 | libgcrypt20_1.10.3-2ubuntu0.2.dsc, libgcrypt20_1.10.3.orig.tar.bz2, libgcrypt20_1.10.3.orig.tar.bz2.asc, libgcrypt20_1.10.3-2ubuntu0.2.debian.tar.xz |
| libgpg-error | LGPL-2.1-or-later | libgpg-error0 1.47-3build2.1 | libgpg-error | 1.47-3build2.1 | libgpg-error_1.47-3build2.1.dsc, libgpg-error_1.47.orig.tar.bz2, libgpg-error_1.47.orig.tar.bz2.asc, libgpg-error_1.47-3build2.1.debian.tar.xz |
| Libidn2 | LGPL-3.0-or-later | libidn2-0 2.3.7-2build1.1 | libidn2 | 2.3.7-2build1.1 | libidn2_2.3.7-2build1.1.dsc, libidn2_2.3.7.orig.tar.gz, libidn2_2.3.7.orig.tar.gz.asc, libidn2_2.3.7-2build1.1.debian.tar.xz |
| libssh | LGPL-2.1-only | libssh-4 0.10.6-2ubuntu0.6 | libssh | 0.10.6-2ubuntu0.6 | libssh_0.10.6-2ubuntu0.6.dsc, libssh_0.10.6.orig.tar.xz, libssh_0.10.6.orig.tar.xz.asc, libssh_0.10.6-2ubuntu0.6.debian.tar.xz |
| Libtasn1 | LGPL-2.1-or-later | libtasn1-6 4.19.0-3ubuntu0.24.04.2 | libtasn1-6 | 4.19.0-3ubuntu0.24.04.2 | libtasn1-6_4.19.0-3ubuntu0.24.04.2.dsc, libtasn1-6_4.19.0.orig.tar.gz, libtasn1-6_4.19.0.orig.tar.gz.asc, libtasn1-6_4.19.0-3ubuntu0.24.04.2.debian.tar.xz |
| libunistring | LGPL-3.0-or-later | libunistring5 1.1-2build1.1 | libunistring | 1.1-2build1.1 | libunistring_1.1-2build1.1.dsc, libunistring_1.1.orig.tar.xz, libunistring_1.1.orig.tar.xz.asc, libunistring_1.1-2build1.1.debian.tar.xz |
| Nettle | LGPL-3.0-or-later | libhogweed6t64 3.9.1-2.2build1.1, libnettle8t64 3.9.1-2.2build1.1 | nettle | 3.9.1-2.2build1.1 | nettle_3.9.1-2.2build1.1.dsc, nettle_3.9.1.orig.tar.gz, nettle_3.9.1.orig.tar.gz.asc, nettle_3.9.1-2.2build1.1.debian.tar.xz |
| Qt 6 (qtbase, qtsvg, qtwayland) | LGPL-3.0-only | libqt6core6t64 6.4.2+dfsg-21.1build5, libqt6dbus6t64 6.4.2+dfsg-21.1build5, libqt6gui6t64 6.4.2+dfsg-21.1build5, libqt6opengl6t64 6.4.2+dfsg-21.1build5, libqt6openglwidgets6t64 6.4.2+dfsg-21.1build5, libqt6widgets6t64 6.4.2+dfsg-21.1build5 | qt6-base | 6.4.2+dfsg-21.1build5 | qt6-base_6.4.2+dfsg-21.1build5.dsc, qt6-base_6.4.2+dfsg.orig.tar.xz, qt6-base_6.4.2+dfsg-21.1build5.debian.tar.xz |
| Qt 6 (qtbase, qtsvg, qtwayland) | LGPL-3.0-only | libqt6svg6 6.4.2-4ubuntu3 | qt6-svg | 6.4.2-4ubuntu3 | qt6-svg_6.4.2-4ubuntu3.dsc, qt6-svg_6.4.2.orig.tar.xz, qt6-svg_6.4.2-4ubuntu3.debian.tar.xz |
| Qt 6 (qtbase, qtsvg, qtwayland) | LGPL-3.0-only | libqt6waylandclient6 6.4.2-5build3, libqt6waylandeglclienthwintegration6 6.4.2-5build3, qt6-wayland 6.4.2-5build3 | qt6-wayland | 6.4.2-5build3 | qt6-wayland_6.4.2-5build3.dsc, qt6-wayland_6.4.2.orig.tar.xz, qt6-wayland_6.4.2-5build3.debian.tar.xz |
| librtmp | LGPL-2.1-or-later | librtmp1 2.4+20151223.gitfa8646d.1-2build7 | rtmpdump | 2.4+20151223.gitfa8646d.1-2build7 | rtmpdump_2.4+20151223.gitfa8646d.1-2build7.dsc, rtmpdump_2.4+20151223.gitfa8646d.1.orig.tar.gz, rtmpdump_2.4+20151223.gitfa8646d.1-2build7.debian.tar.xz |
| libsystemd | LGPL-2.1-or-later | libsystemd0 255.4-1ubuntu8.19 | systemd | 255.4-1ubuntu8.19 | systemd_255.4-1ubuntu8.19.dsc, systemd_255.4.orig.tar.gz, systemd_255.4-1ubuntu8.19.debian.tar.xz |
| VOLK | LGPL-3.0-or-later | libvolk3.1t64 3.1.2-1.1build1 | volk | 3.1.2-1.1build1 | volk_3.1.2-1.1build1.dsc, volk_3.1.2.orig.tar.gz, volk_3.1.2-1.1build1.debian.tar.xz |

## Libraries inside a Python package

These come inside a Python package's own binary distribution, not from Ubuntu. Each was identified by the GNU
build ID of the file in the ZIP, which is that of the named build, and the file below is that build's source
package (216.7 MB together; also in `SHA256SUMS`).

| Library | In the ZIP | Build ID | Built as | Source | From |
|---|---|---|---|---|---|
| libquadmath (LGPL-2.1-or-later) (NumPy (with OpenBLAS, libgfortran, libquadmath in numpy.libs)) | python/site-packages/numpy.libs/libquadmath-96973f99-934c22de.so.0.0.0 | `549b4c82347785459571c79239872ad31509dcf4` | libquadmath-4.8.5-44.el7.x86_64 (CentOS 7) | gcc-4.8.5-44.el7.src.rpm | https://vault.centos.org/7.9.2009/os/Source/SPackages/gcc-4.8.5-44.el7.src.rpm |
| libgfortran (GPL-3.0-or-later with the GCC Runtime Library Exception) (NumPy (with OpenBLAS, libgfortran, libquadmath in numpy.libs)) | python/site-packages/numpy.libs/libgfortran-040039e1-0352e75f.so.5.0.0 | `5bbe74eb6855e0a2c043c0bec2f484bf3e9f14c0` | libgfortran5-8.3.1-2.1.1.el7.x86_64 (CentOS 7) | gcc-libraries-8.3.1-2.1.1.el7.src.rpm | https://vault.centos.org/7.9.2009/os/Source/SPackages/gcc-libraries-8.3.1-2.1.1.el7.src.rpm |
