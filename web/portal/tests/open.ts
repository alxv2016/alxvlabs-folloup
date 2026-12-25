import { expect, type Page, type TestInfo } from "@playwright/test"

/** Opens the page on one fixture, in a session of this test's own, so no test sees another's writes; waits until the
    state has drawn, as the person would: the page out of inert and the Time card's date line written. */
export async function open(page: Page, info: TestInfo, fixture = "default"): Promise<void> {
  const session = `${info.project.name}-${info.testId}-${info.retry}`
  await page.goto(`/?fixture=${fixture}&session=${session}`)
  await expect(page.locator("#page")).not.toHaveAttribute("inert", /.*/)
  await expect(page.locator("#time-date")).not.toBeEmpty()
}

/** The state the mock holds for this test's session now, read as the page reads it. */
export async function stateOf(page: Page): Promise<any> {
  const query = new URL(page.url()).search
  const res = await page.request.get(`/api/state${query}`)
  return res.json()
}
