# Add the dashboard to the firmware repository

Copy the `dashboard` and `.github` folders into the root of the existing repository. Do not copy MQTT credentials into either folder.

## Verify locally

```powershell
py -m http.server 8080
```

Open `http://localhost:8080/dashboard/` and verify that the interface loads. The control buttons remain disabled until the MQTT connection succeeds.

## Commit and push

```powershell
git status --short
git switch -c feature/mqtt-dashboard
git add dashboard .github/workflows/deploy-dashboard.yml
git diff --cached --check
git diff --cached --stat
git commit -m "Add MQTT irrigation dashboard"
git push -u origin feature/mqtt-dashboard
```

Open GitHub, create a pull request from `feature/mqtt-dashboard` into `main`, inspect the file list, and merge it. The GitHub Pages workflow runs after the change reaches `main`.

## Enable GitHub Pages once

1. Open the repository on GitHub.
2. Go to **Settings → Pages**.
3. Under **Build and deployment**, select **GitHub Actions** as the source.
4. Open the **Actions** tab and select **Deploy irrigation dashboard**.
5. Wait for the run to finish, then open the URL shown in the deployment step.
