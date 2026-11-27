# Build a Windows DLL without installing Visual Studio locally

This project includes `.github/workflows/windows-build.yml` for a hosted Windows Server 2022 runner.

## Steps
1. Put the project contents in a GitHub repository (the `.github` folder must be at repository root).
2. Open the repository's **Actions** tab.
3. Select **Windows x64 build** and choose **Run workflow** (or push a tag such as `v1.0.0-rc1`).
4. Wait for the job to finish. A successful job uploads the artifact `StabilityGuard-MO2-Fallout4-1.10.163`.
5. Download the artifact ZIP from the workflow run. It contains a `Data` folder suitable for MO2's **Install a new mod from archive** action.

The workflow proves only that the Windows compiler produced a DLL and that expected package files exist. It does not prove the plugin loads in Fallout 4 or repairs a crash. Test in a separate MO2 profile with copied saves.
