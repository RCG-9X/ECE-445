# ECE 445 Fall 2026 digital notebook submission

**Student** Ziteng Qian · **Team** 18 · **TA** Pusong Li

The December 7 course email, *CLASSmail ECE445 – ECE 445 Final Week Reminders and Submissions*, instructs teams using digital notebooks to give the TA repository access and have each student's latest version pushed by **Thursday, December 10, 2026, at 11:59 p.m. Central**. The email directs physical notebooks to Reading Day lab checkout. It schedules checkout for **December 10, 3:00–4:30 p.m. Central**, with at least one member of each team attending to return borrowed parts and clear the project's lab storage. The Canvas repository-link instructions and PACE PDF in that announcement concern the final report. The available Fall 2026 instructions give no separate Canvas or PACE upload for the digital notebook. [Course notebook guidelines](https://courses.grainger.illinois.edu/ece445/guidelines/lab-notebook.asp) · [Lab checkout guidelines](https://courses.grainger.illinois.edu/ece445/guidelines/checkout.asp)

1. **Check the signed revision.** Ziteng Qian personally approved the notebook on 2026-12-10 (Central Time) and authorized all 31 typed signatures. Slide 6 calls for a signature at the end of each entry. The electronic guidance and final-week email leave the format unspecified. If Pusong Li requests a different method, follow that instruction and record the actual signing date separately from the engineering dates.
2. **Place the folder in the private team repository.** Access [RCG-9X/ECE-445](https://github.com/RCG-9X/ECE-445) using the GitHub account with team access. The observed `main` branch has `notebooks/jiaao2/` and `notebooks/junweip2/`. Extract the ZIP directly at the repository root so that the result is `notebooks/zitengq2/README.md`, with `images/` and `evidence/` alongside it.
3. **Commit and push the current copy.** Run the following or use your existing clean clone. The ZIP path is an example. If your account cannot push directly to `main`, follow the team's branch and pull-request process and ensure that the TA can see the current notebook by the deadline.

   ```bash
   git clone https://github.com/RCG-9X/ECE-445.git
   cd ECE-445
   unzip /path/to/ECE445_Team18_Ziteng_Qian_Lab_Notebook.zip
   git add -- notebooks/zitengq2
   git diff --cached --stat
   git commit -m "Add Ziteng Qian's ECE 445 lab notebook"
   git push origin main
   ```

4. **Verify the actual submission.** Open the committed [notebook location](https://github.com/RCG-9X/ECE-445/tree/main/notebooks/zitengq2). Check the diagrams, equations, tables, evidence links and sign-off in the rendered README. Confirm that Pusong Li can access the private repository and its current notebook. If you lack repository admin rights, ask the repo owner to confirm or grant access using the TA's verified GitHub account. Confirm the team's Reading Day checkout with the member who attended. Repository publication, TA access and checkout are separate actions.
