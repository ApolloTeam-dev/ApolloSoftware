/* Install-ApolloVNC: starts install-avnc-gui from the folder of this program.
 * Uninstall-ApolloVNC (built with -DUNINSTALL): the same with --uninstall.
 *
 * The file manager (Caja) asks "Run / Display / ..." for scripts and warns
 * about .desktop files from an archive, but starts programs directly.
 * Built with -no-pie: file managers may take a PIE file for a library.
 */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int main(int argc, char **argv)
{
	static const char script[] = "install-avnc-gui";
	char path[4096];
	char *args[8] = { "bash", path };
	char *slash;
	int i, n, a = 2;

	n = readlink("/proc/self/exe", path, sizeof(path) - sizeof(script));
	if (n <= 0 || n >= (int)(sizeof(path) - sizeof(script)))
	{
		fprintf(stderr, "Can't find the folder of the installer.\n");
		return 1;
	}
	path[n] = 0;
	slash = strrchr(path, '/');
	strcpy(slash + 1, script);

#ifdef UNINSTALL
	args[a++] = "--uninstall";
#endif
	for (i = 1; i < argc && a < 7; i++)		/* e.g. --dry-run */
		args[a++] = argv[i];
	execv("/bin/bash", args);
	perror("/bin/bash");
	return 1;
}
