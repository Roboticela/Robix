# Using a staged Robix release

Keep Bin, Packages, Shared, Library, and Documentation together when you move Robix. Add the installation's Bin directory to your PATH. Run `Robix --Version` or `Robixc --Version` to see the installed version.

Put your Robix projects outside the installation. Run `Robix Program.rx` to interpret a source file or `Robixc Program.rx` to build it. Use `Robix --Help` and `Robixc --Help` for available options.

Close Robix tools before updating the installation. Keep the original staged release if you need to repair it. Updates preserve user-installed packages in Packages/Installed.
