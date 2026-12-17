# ical

ical is an X based Calendar Program. It is written mostly in Tcl9/Tk9
with some C++ code.

## Contents of this folder

This folder contains the source for ical. Its documentation is in `doc`
and is built from the files in `developer.tools`.

## How to build ical from source

### Fedora

ical is in the Fedora repositories, so a simple

> sudo dnf install ical

will install the package. You can rebuild that package from source
by running:

> dnf download --source ical<br>
> rpmbuild --rebuild ical*.src.rpm

### Ubuntu, macOS

If you have forked the project on GitHub, then manually run the
appropriate release workflow and download the build artifacts when it
finishes.

If you have cloned the project to a local working directory, then run
the appropriate script in pkg/build-scripts. These scripts were generated
by Claude Opus 5.5 from the corresponding GitHub workflows, and have
not been tested.

### Other systems

To build from the source tarball, extract the files, then

> libtoolize --copy --force<br>
> aclocal<br>
> autoheader<br>
> automake --add-missing<br>
> autoconf<br>
> ./configure<br>
> make<br>
> make install
